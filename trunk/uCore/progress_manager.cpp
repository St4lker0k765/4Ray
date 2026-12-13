#include "stdafx.h"
#include "progress_item.h"

UCORE_API progress_manager* g_progress_manager = nullptr;

progress_manager::progress_manager()
{
	R_ASSERT(!g_progress_manager);
	g_progress_manager = this;
}

progress_manager::~progress_manager()
{
	if (g_progress_manager == this)
		g_progress_manager = nullptr;
}

void progress_manager::add_callback(const fastdelegate::FastDelegate2<const char*, float, void>& cb)
{
	_callbacks.push_back(cb);
}

const progress_item* progress_manager::last()
{
	return _items.empty() ? nullptr : _items.back();
}

void progress_manager::lock()
{
	_items_lock.lock();
}

void progress_manager::unlock()
{
	_items_lock.unlock();
}

int progress_manager::not_empty() const
{
	const_cast<threading::spin_lock&>(_items_lock).lock();
	const int count = static_cast<int>(_items.size());
	const_cast<threading::spin_lock&>(_items_lock).unlock();
	return count;
}

progress_item::progress_item(const char* text, const char* info_str, float max)
	: _max(max), _current(0.0f), _last_updated(0.0f), _text(text ? text : ""), _info(info_str ? info_str : ""), _canceled(0)
{
}

progress_item::progress_item(const char* text, int max)
	: progress_item(text, "", static_cast<float>(max))
{
}

progress_item::progress_item(const char* text, u32 max)
	: progress_item(text, "", static_cast<float>(max))
{
}

progress_item::progress_item(const char* text, float max)
	: progress_item(text, "", max)
{
}

int progress_item::inc(const char* info_str)
{
	return update(_current + 1.0f, info_str);
}

int progress_item::info(const char* info_str)
{
	_info = info_str ? info_str : "";
	return _canceled ? 0 : 1;
}

int progress_item::update(float current, const char* info_str)
{
	_current = current;
	if (info_str)
		_info = info_str;
	return _canceled ? 0 : 1;
}

void progress_manager::on_update(const char* text, float max)
{
	for (auto& cb : _callbacks)
		cb(text, max);
}
