#pragma once

#include "libtimer.h"

class UCORE_API progress_item
{
public:
	float _max = 0.0f;
	float _current = 0.0f;
	float _last_updated = 0.0f;
	u_string _text;
	u_string _info;
	timing::timer _timer;
	volatile int _canceled = 0;
};

class UCORE_API progress_manager
{
protected:
	u_vector<const progress_item*> _items;
	threading::spin_lock _items_lock;
	u_vector<fastdelegate::FastDelegate2<const char*, float, void>> _callbacks;

	void on_update(const char* text, float max);

public:
	progress_manager();
	~progress_manager();

	void add_callback(const fastdelegate::FastDelegate2<const char*, float, void>& cb);
	const progress_item* last();
	void lock();
	void unlock();
	u32 not_empty();
};

extern UCORE_API progress_manager* g_progress_manager;
