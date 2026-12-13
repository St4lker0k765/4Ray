#pragma once

#include "libtimer.h"

class UCORE_API progress_item
{
public:
	float _max = 0.0f;
	float _current = 0.0f;
	float _last_updated = 0.0f;
	u_string<32> _text;
	u_string<32> _info;
	timing::timer _timer;
	volatile int _canceled = 0;

	progress_item(const char* text, const char* info, float max);
	progress_item(const char* text, int max);
	progress_item(const char* text, u32 max);
	progress_item(const char* text, float max);

	int canceled() const { return _canceled; }
	void canceled(int v) const { const_cast<volatile int&>(_canceled) = v; }
	int inc(const char* info = nullptr);
	int info(const char* info);
	const u_string<32>& text() const { return _text; }
	int update(float current, const char* info = nullptr);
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
	int not_empty() const;
};

extern UCORE_API progress_manager* g_progress_manager;
