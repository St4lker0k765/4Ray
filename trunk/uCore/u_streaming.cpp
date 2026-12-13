#include "stdafx.h"
#include "u_streaming.h"

streaming::wi::wi(const str_shared& name) : fn(name) {}
streaming::wi::wi(const wi& other) = default;
streaming::wi::~wi() = default;
streaming::wi& streaming::wi::operator=(const wi& other) = default;

void streaming::wi::_download()
{
	if (!file && fn.size())
		file = vfs::ropen(fn.c_str());
}

void streaming::wi::_decompress() {}
void streaming::wi::process() {}
int streaming::wi::need_ooo_process() { return 0; }
void streaming::wi::commit() {}

void streaming::wi::_decompress_buf(u8* /*dst*/, u32 /*dst_size*/) {}

streaming::server::server() : _commit_access("streaming_commit") {}
streaming::server::~server() { destroy(); }

void streaming::server::initialize() {}

void streaming::server::destroy()
{
	exit = true;
}

void streaming::server::add(wi* item)
{
	if (!item)
		return;
	item->_download();
	item->_decompress();
	item->process();
	_commit_access.lock();
	_commit.push_back(item);
	_commit_access.unlock();
}

void streaming::server::add_hi(wi* item)
{
	add(item);
}

int streaming::server::commit(int /*count*/)
{
	_commit_access.lock();
	for (u16 i = 0; i < _commit.size(); ++i)
	{
		if (_commit[i])
			_commit[i]->commit();
	}
	_commit.clear();
	_commit_access.unlock();
	return 1;
}

bool streaming::server::empty()
{
	return _commit.empty() && inprogress == 0;
}
