#include "stdafx.h"
#include "vfs.h"

namespace
{
	vfs::package_registry* s_package_registry = nullptr;
}

vfs::package_registry::package_registry()
{
	_dlc_downloaded = 0;
	max_chunk_id = 0;
	max_downloaded_chunk_id = 0;
	format_ = epackage_format_uncompressed;
	vfs::trace.begin();
	s_package_registry = this;
}

vfs::package_registry::~package_registry()
{
	if (s_package_registry == this)
		s_package_registry = nullptr;
}

void vfs::registry()
{
	if (!s_package_registry)
		s_package_registry = new vfs::package_registry();
}

bool vfs::registry_exists()
{
	return s_package_registry != nullptr;
}
