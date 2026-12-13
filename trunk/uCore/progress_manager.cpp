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

u32 progress_manager::not_empty()
{
	_items_lock.lock();
	const u32 count = static_cast<u32>(_items.size());
	_items_lock.unlock();
	return count;
}

void progress_manager::on_update(const char* text, float max)
{
	for (auto& cb : _callbacks)
		cb(text, max);
}
