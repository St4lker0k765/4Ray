#include "stdafx.h"
#include "vfs.h"
#include "vfs_path_notifier.h"

vfs::path_notifier* vfs::path_notifier::_instance = nullptr;

namespace
{
	bool match_pattern_ci(const char* pattern, const char* str)
	{
		if (!pattern || !*pattern || std::strcmp(pattern, "*") == 0 || std::strcmp(pattern, "*.*") == 0)
			return true;

		while (*pattern && *str)
		{
			if (*pattern == '*')
			{
				++pattern;
				if (!*pattern)
					return true;
				while (*str)
				{
					if (match_pattern_ci(pattern, str))
						return true;
					++str;
				}
				return false;
			}
			if (*pattern != '?' && std::tolower(static_cast<unsigned char>(*pattern)) != std::tolower(static_cast<unsigned char>(*str)))
				return false;
			++pattern;
			++str;
		}
		while (*pattern == '*')
			++pattern;
		return *pattern == '\0' && *str == '\0';
	}

	bool pattern_match_path(const char* full_path, const char* dir, const u_vector<str_shared>& masks)
	{
		if (!full_path || !dir)
			return false;

		const size_t dir_len = std::strlen(dir);
		if (_strnicmp(full_path, dir, dir_len) != 0)
			return false;

		if (masks.empty())
			return true;

		const char* rel = full_path + dir_len;
		for (const auto& mask : masks)
		{
			if (match_pattern_ci(mask.c_str(), rel))
				return true;
		}
		return false;
	}
}

vfs::path_notifier::filter::filter(const char* dir, const char* masks, u32 flags)
	: _dir(dir), _flags(flags)
{
	if (masks && *masks)
	{
		const char* cur = masks;
		while (*cur)
		{
			const char* comma = std::strchr(cur, ',');
			if (comma)
			{
				if (comma > cur)
				{
					string256 tok{};
					const size_t len = std::min<size_t>(comma - cur, sizeof(tok) - 1);
					std::memcpy(tok, cur, len);
					tok[len] = '\0';
					_masks.push_back(str_shared(tok));
				}
				cur = comma + 1;
			}
			else
			{
				_masks.push_back(str_shared(cur));
				break;
			}
		}
	}

	for (const auto& m : _masks)
		_masks_abi.push_back(m);

	if (vfs::path_notifier::_instance)
		vfs::path_notifier::_instance->add_filter(this);
}

vfs::path_notifier::filter::~filter()
{
	if (vfs::path_notifier::_instance)
		vfs::path_notifier::_instance->remove_filter(this);
}

bool vfs::path_notifier::filter::check_modified(const str_shared* file)
{
	if (!_modified)
		return false;

	if ((_flags & ff_buffer_modified) == 0)
		return true;

	if (!file)
		return false;

	return std::find(_buffer.begin(), _buffer.end(), *file) != _buffer.end();
}

void vfs::path_notifier::filter::set_modified(const str_shared* file)
{
	threading::spin_lock::lock();
	_modified = 1;
	if ((_flags & ff_buffer_modified) != 0 && file)
		_buffer.push_back(*file);
	threading::spin_lock::unlock();
}

bool vfs::path_notifier::filter::check_and_reset(u_vector<str_shared>* buffer)
{
	threading::spin_lock::lock();
	R_ASSERT(!buffer || (_flags & ff_buffer_modified) != 0);

	if (!_modified)
	{
		threading::spin_lock::unlock();
		return false;
	}

	if (buffer)
	{
		const s64 expire_time = vfs::local_time() + 3;
		for (const auto& rel : _buffer)
		{
			string_path full_path{};
			sz_cpy(full_path, sizeof(full_path), _dir.c_str());
			sz_cat(full_path, sizeof(full_path), rel.c_str());
			if (vfs::path_notifier::_instance)
				vfs::path_notifier::_instance->add_exclude(str_shared(full_path), expire_time);
		}
		buffer->swap(_buffer);
		_buffer.clear();
	}

	_modified = 0;
	threading::spin_lock::unlock();
	return true;
}

int vfs::path_notifier::filter::check_and_reset(u_vector16<str_shared, allocator_t, u16>* buffer)
{
	u_vector<str_shared> tmp;
	const bool res = check_and_reset(buffer ? &tmp : nullptr);
	if (res && buffer)
	{
		for (const auto& s : tmp)
			buffer->push_back(s);
	}
	return res ? 1 : 0;
}

vfs::path_notifier::excluder::excluder(const char* file) : _file(file)
{
	R_ASSERT(!std::strstr(file, "\\\\"));
	if (vfs::path_notifier::_instance)
		vfs::path_notifier::_instance->exclude_begin(_file);
}

vfs::path_notifier::excluder::~excluder()
{
	if (vfs::path_notifier::_instance)
		vfs::path_notifier::_instance->exclude_end(_file);
}

vfs::path_notifier::disabler::disabler()
{
	if (vfs::path_notifier::_instance)
		vfs::path_notifier::_instance->enabled(false);
}

vfs::path_notifier::disabler::~disabler()
{
	if (vfs::path_notifier::_instance)
		vfs::path_notifier::_instance->enabled(true);
}

vfs::path_notifier::path_notifier(const char* dir, int /*flags*/)
	: _dir(dir)
{
}

vfs::path_notifier::~path_notifier()
{
	terminate();
}

void vfs::path_notifier::enabled(bool value)
{
	_enabled = value;
	if (value)
		_enabled_time = vfs::local_time();
}

void vfs::path_notifier::terminate()
{
	if (_instance)
	{
		_instance->_terminated = true;
		if (_instance->_handle != INVALID_HANDLE_VALUE)
		{
			CancelIo(_instance->_handle);
			CloseHandle(_instance->_handle);
			_instance->_handle = INVALID_HANDLE_VALUE;
		}
		if (_thread)
			WaitForSingleObjectEx(reinterpret_cast<HANDLE>(_thread), INFINITE, TRUE);
		_instance = nullptr;
	}
}

void vfs::path_notifier::add_filter(filter* f)
{
	R_ASSERT(f);
	lock();
	_filters.push_back(f);
	unlock();
}

void vfs::path_notifier::remove_filter(filter* f)
{
	R_ASSERT(f);
	lock();
	auto it = std::find(_filters.begin(), _filters.end(), f);
	R_ASSERT(it != _filters.end());
	_filters.erase(it);
	unlock();
}

vfs::path_notifier::exclude* vfs::path_notifier::find_exclude(const str_shared& file)
{
	for (auto& ex : _excludes)
	{
		if (ex.file == file)
			return &ex;
	}
	return nullptr;
}

void vfs::path_notifier::add_exclude(const str_shared& file, s64 t)
{
	if (exclude* ex = find_exclude(file))
	{
		ex->time = t;
		return;
	}
	_excludes.push_back({ file, t });
}

void vfs::path_notifier::exclude_begin(const str_shared& file)
{
	lock();
	add_exclude(file, 0x7FFFFFFFFFFFFFFFLL);
	unlock();
}

void vfs::path_notifier::exclude_end(const str_shared& file)
{
	lock();
	add_exclude(file, vfs::local_time() + 3);
	unlock();
}

void __cdecl vfs::path_notifier::thread_entry(void* p)
{
	auto* self = static_cast<path_notifier*>(p);
	begin_read(0);
	while (!self->_terminated)
		SleepEx(100, TRUE);
}

void CALLBACK vfs::path_notifier::begin_read(ULONG_PTR /*p*/)
{
	if (_instance && !_instance->_terminated)
	{
		if (!ReadDirectoryChangesW(
			_instance->_handle,
			_instance->_buffer,
			sizeof(_instance->_buffer),
			TRUE,
			FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_ATTRIBUTES |
			FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE,
			&_instance->_out_size,
			&_instance->_overlapped,
			&vfs::path_notifier::read_callback))
		{
			rlog("!ReadDirectoryChangesW call failed");
			_instance->terminate();
		}
	}
}

void CALLBACK vfs::path_notifier::read_callback(DWORD error_code, DWORD bytes_transfered, LPOVERLAPPED overlapped)
{
	if (_instance)
		_instance->on_read(error_code, bytes_transfered, overlapped);
}

void vfs::path_notifier::on_read(DWORD error_code, DWORD bytes_transfered, LPOVERLAPPED /*overlapped*/)
{
	if (_terminated || error_code != 0)
		return;

	QueueUserAPC(&vfs::path_notifier::begin_read, reinterpret_cast<HANDLE>(_thread), 0);
	if (!bytes_transfered)
		return;

	u_vector<u8> local_buf(bytes_transfered);
	std::memcpy(local_buf.data(), _buffer, bytes_transfered);

	const u8* ptr = local_buf.data();
	while (!_terminated)
	{
		const auto* fni = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(ptr);
		wchar_t wname[264]{};
		const size_t wchar_cnt = std::min<size_t>(fni->FileNameLength / sizeof(wchar_t), 260);
		std::memcpy(wname, fni->FileName, wchar_cnt * sizeof(wchar_t));
		wname[wchar_cnt] = L'\0';

		char rel_utf8[272]{};
		wcstombs_s(nullptr, rel_utf8, sizeof(rel_utf8), wname, _TRUNCATE);

		string_path full_path{};
		sz_cpy(full_path, sizeof(full_path), _dir.c_str());
		sz_cat(full_path, sizeof(full_path), rel_utf8);
		_strlwr_s(full_path, sizeof(full_path));

		if (!std::strstr(full_path, ".svn"))
		{
			const str_shared full_shared(full_path);
			const bool is_modify = (fni->Action == FILE_ACTION_MODIFIED);
			const s64 age = static_cast<s64>(vfs::file_age_os(full_path));

			lock();
			for (filter* flt : _filters)
			{
				const u32 flags = flt->_flags;
				if (!_enabled && (flags & ff_always_enabled) == 0)
					continue;
				if (!is_modify && (flags & ff_modified_only) == 0)
					continue;
				if (!pattern_match_path(full_path, flt->dir().c_str(), flt->_masks))
					continue;

				const char* rel_to_filter = full_path + std::strlen(flt->dir().c_str());
				const str_shared rel_shared(rel_to_filter);
				if (flt->check_modified(&rel_shared))
					continue;
				if (fni->Action == FILE_ACTION_MODIFIED && (flags & ff_ignore_old) == 0 && age < _enabled_time)
					continue;

				if (!is_modify || (flags & ff_ignore_excludes) != 0)
				{
					flt->set_modified(&rel_shared);
					rlog("path_notifier action %d on %s", fni->Action, full_path);
				}
				else
				{
					exclude* ex = find_exclude(full_shared);
					if (!ex || age >= ex->time)
					{
						flt->set_modified(&rel_shared);
						rlog("path_notifier action %d on %s", fni->Action, full_path);
					}
				}
			}
			unlock();
		}

		if (fni->NextEntryOffset == 0)
			break;
		ptr += fni->NextEntryOffset;
	}
}
