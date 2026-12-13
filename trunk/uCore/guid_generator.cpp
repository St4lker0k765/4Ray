#include "stdafx.h"
#include <rpc.h>
#include <intrin.h>

#pragma comment(lib, "rpcrt4.lib")

UCORE_API guid generate_guid()
{
	GUID raw{};
	const RPC_STATUS st = UuidCreate(&raw);
	if (st != RPC_S_OK && st != RPC_S_UUID_LOCAL_ONLY)
	{
		guid out = guid::zero();
		const u64 tsc = __rdtsc();
		std::memcpy(out.data, &tsc, sizeof(tsc));
		return out;
	}

	guid out{};
	std::memcpy(out.data, &raw, sizeof(out.data));
	return out;
}

char* u_guid_to_string(const GUID& uuid, char* str, u32 str_size)
{
	R_ASSERT(str && str_size);
	std::snprintf(
		str,
		str_size,
		"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
		uuid.Data1,
		uuid.Data2,
		uuid.Data3,
		uuid.Data4[0],
		uuid.Data4[1],
		uuid.Data4[2],
		uuid.Data4[3],
		uuid.Data4[4],
		uuid.Data4[5],
		uuid.Data4[6],
		uuid.Data4[7]);
	return str;
}

GUID u_guid_from_string(const char* str)
{
	GUID result{};
	if (!str)
	{
		debug::fatal("Can not parse guid string!");
		return result;
	}

	const char* p = str;
	const bool braced = (*p == '{');
	if (braced)
		++p;

	char* end = nullptr;
	char tmp[3]{};
	result.Data1 = std::strtoul(p, &end, 16);
	if (end != p + 8 || *end != '-')
		goto fail;

	p = end + 1;
	result.Data2 = static_cast<unsigned short>(std::strtoul(p, &end, 16));
	if (end != p + 4 || *end != '-')
		goto fail;

	p = end + 1;
	result.Data3 = static_cast<unsigned short>(std::strtoul(p, &end, 16));
	if (end != p + 4 || *end != '-')
		goto fail;

	p = end + 1;
	for (int i = 0; i < 2; ++i)
	{
		std::strncpy(tmp, p, 2);
		result.Data4[i] = static_cast<unsigned char>(std::strtoul(tmp, &end, 16));
		if (end != tmp + 2)
			goto fail;
		p += 2;
	}
	if (*p != '-')
		goto fail;
	++p;

	for (int i = 2; i < 8; ++i)
	{
		std::strncpy(tmp, p, 2);
		result.Data4[i] = static_cast<unsigned char>(std::strtoul(tmp, &end, 16));
		if (end != tmp + 2)
			goto fail;
		p += 2;
	}

	if (braced)
	{
		if (*p != '}')
			goto fail;
		++p;
	}
	if (*p != '\0')
		goto fail;

	return result;

fail:
	debug::fatal("Can not parse guid string!");
	return GUID{};
}

UCORE_API void guid2str(const guid& g, u_string<32>& result)
{
	GUID raw{};
	std::memcpy(&raw, g.data, sizeof(raw));
	char buf[64]{};
	u_guid_to_string(raw, buf, sizeof(buf));
	result.assign(buf, std::strlen(buf));
}

UCORE_API void guid2str(const guid& g, char* str, u32 str_size)
{
	GUID raw{};
	std::memcpy(&raw, g.data, sizeof(raw));
	u_guid_to_string(raw, str, str_size);
}

UCORE_API bool str2guid(const char* s, guid& g)
{
	const GUID raw = u_guid_from_string(s);
	std::memcpy(g.data, &raw, sizeof(g.data));
	return true;
}
