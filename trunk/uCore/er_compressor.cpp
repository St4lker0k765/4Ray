#include "stdafx.h"

struct ENetBuffer
{
	size_t dataLength;
	void* data;
};

struct ENetSymbol
{
	u8 value;
	u8 count;
	u16 under;
	u16 left;
	u16 right;
	u16 symbols;
	u16 escapes;
	u16 total;
	u16 parent;
};

namespace
{
	u16 enet_symbol_rescale(ENetSymbol* symbol)
	{
		u16 total = 0;
		for (;;)
		{
			symbol->count -= symbol->count >> 1;
			symbol->under = symbol->count;
			if (symbol->left)
				symbol->under += enet_symbol_rescale(symbol + symbol->left);
			total += symbol->under;
			if (!symbol->right)
				break;
			symbol += symbol->right;
		}
		return total;
	}
}

size_t enet_range_coder_compress(
	void* context,
	const ENetBuffer* inBuffers,
	size_t inBufferCount,
	size_t inLimit,
	u8* outData,
	size_t outLimit)
{
	auto* symbols = static_cast<ENetSymbol*>(context);
	if (!symbols || !inBufferCount || !inLimit)
		return 0;

	u8* outStart = outData;
	u8* outEnd = outData + outLimit;
	u32 encodeLow = 0;
	u32 encodeRange = 0xFFFFFFFFu;

	const u8* inData = static_cast<const u8*>(inBuffers->data);
	const u8* inEnd = inData + inBuffers->dataLength;
	++inBuffers;
	--inBufferCount;

	u16 predicted = 0;
	u16 order = 0;
	size_t nextSymbol = 1;

	auto flush_byte = [&]() -> bool {
		if (outData >= outEnd)
			return false;
		*outData++ = static_cast<u8>(encodeLow >> 24);
		encodeLow <<= 8;
		encodeRange <<= 8;
		return true;
	};

	symbols[0] = ENetSymbol{};
	symbols[0].escapes = 0x100;
	symbols[0].total = 0x101;

	for (;;)
	{
		if (inData >= inEnd)
		{
			if (inBufferCount == 0)
				break;
			inData = static_cast<const u8*>(inBuffers->data);
			inEnd = inData + inBuffers->dataLength;
			++inBuffers;
			--inBufferCount;
			continue;
		}

		const u8 byte = *inData++;
		ENetSymbol* root = &symbols[predicted];
		u16* parent_link = &order;
		u16 cur_count = 0;

		while (root != symbols)
		{
			u16 under = 0;
			cur_count = 0;
			ENetSymbol* sym = nullptr;

			if (!root->symbols)
			{
				sym = &symbols[nextSymbol++];
				*sym = ENetSymbol{};
				sym->value = byte;
				sym->count = 2;
				sym->under = 2;
				root->symbols = static_cast<u16>(sym - root);
			}
			else
			{
				ENetSymbol* node = root + root->symbols;
				for (;;)
				{
					if (byte < node->value)
					{
						node->under += 2;
						if (!node->left)
						{
							sym = &symbols[nextSymbol++];
							*sym = ENetSymbol{};
							sym->value = byte;
							sym->count = 2;
							sym->under = 2;
							node->left = static_cast<u16>(sym - node);
							break;
						}
						node += node->left;
					}
					else if (byte > node->value)
					{
						under += node->under;
						if (!node->right)
						{
							sym = &symbols[nextSymbol++];
							*sym = ENetSymbol{};
							sym->value = byte;
							sym->count = 2;
							sym->under = 2;
							node->right = static_cast<u16>(sym - node);
							break;
						}
						node += node->right;
					}
					else
					{
						cur_count = node->count;
						under += node->under - cur_count;
						node->under += 2;
						node->count = static_cast<u8>(cur_count + 2);
						sym = node;
						break;
					}
				}
			}

			*parent_link = static_cast<u16>(sym - symbols);
			parent_link = &sym->parent;

			if (cur_count > 0)
			{
				const u32 scale = encodeRange / root->total;
				encodeLow += scale * (under + root->escapes);
				encodeRange = cur_count * scale;
				while ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u || encodeRange < 0x10000u)
				{
					if ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u && encodeRange >= 0x10000u)
						break;
					if ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u)
						encodeRange = static_cast<u16>(-static_cast<s16>(encodeLow));
					if (!flush_byte())
						return 0;
				}
			}
			else
			{
				if (root->escapes && root->escapes < root->total)
				{
					encodeRange = root->escapes * (encodeRange / root->total);
					while ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u || encodeRange < 0x10000u)
					{
						if ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u && encodeRange >= 0x10000u)
							break;
						if ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u)
							encodeRange = static_cast<u16>(-static_cast<s16>(encodeLow));
						if (!flush_byte())
							return 0;
					}
				}
				root->escapes += 5;
				root->total += 5;
			}

			root->total += 2;
			if (cur_count > 251 || root->total > 0xFF00u)
			{
				const u16 rescaled = root->symbols ? enet_symbol_rescale(root + root->symbols) : 0;
				root->escapes -= root->escapes >> 1;
				root->total = root->escapes + rescaled;
			}

			if (cur_count > 0)
				break;
			root = &symbols[root->parent];
		}

		if (root == symbols)
		{
			u16 under = byte;
			u16 cur = 1;
			ENetSymbol* sym = nullptr;

			if (!symbols[0].symbols)
			{
				sym = &symbols[nextSymbol++];
				*sym = ENetSymbol{};
				sym->value = byte;
				sym->count = 3;
				sym->under = 3;
				symbols[0].symbols = static_cast<u16>(sym - symbols);
			}
			else
			{
				ENetSymbol* node = symbols + symbols[0].symbols;
				for (;;)
				{
					if (byte < node->value)
					{
						node->under += 3;
						if (!node->left)
						{
							sym = &symbols[nextSymbol++];
							*sym = ENetSymbol{};
							sym->value = byte;
							sym->count = 3;
							sym->under = 3;
							node->left = static_cast<u16>(sym - node);
							break;
						}
						node += node->left;
					}
					else if (byte > node->value)
					{
						under += node->under;
						if (!node->right)
						{
							sym = &symbols[nextSymbol++];
							*sym = ENetSymbol{};
							sym->value = byte;
							sym->count = 3;
							sym->under = 3;
							node->right = static_cast<u16>(sym - node);
							break;
						}
						node += node->right;
					}
					else
					{
						cur = node->count + 1;
						under += node->under - node->count;
						node->under += 3;
						node->count = static_cast<u8>(node->count + 3);
						sym = node;
						break;
					}
				}
			}

			*parent_link = static_cast<u16>(sym - symbols);
			const u32 scale = encodeRange / symbols[0].total;
			encodeLow += scale * (under + symbols[0].escapes);
			encodeRange = cur * scale;

			while ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u || encodeRange < 0x10000u)
			{
				if ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u && encodeRange >= 0x10000u)
					break;
				if ((encodeLow ^ (encodeLow + encodeRange)) >= 0x1000000u)
					encodeRange = static_cast<u16>(-static_cast<s16>(encodeLow));
				if (!flush_byte())
					return 0;
			}

			symbols[0].total += 3;
			if (cur > 250 || symbols[0].total > 0xFF00u)
			{
				const u16 rescaled = symbols[0].symbols ? enet_symbol_rescale(symbols + symbols[0].symbols) : 0;
				symbols[0].escapes -= symbols[0].escapes >> 1;
				symbols[0].total = symbols[0].escapes + rescaled + 256;
			}
		}

		predicted = order;
		if (nextSymbol >= 0xFFEu)
		{
			symbols[0] = ENetSymbol{};
			symbols[0].escapes = 0x100;
			symbols[0].total = 0x101;
			predicted = 0;
			order = 0;
			nextSymbol = 1;
		}
	}

	while (encodeLow != 0)
	{
		if (outData >= outEnd)
			return 0;
		*outData++ = static_cast<u8>(encodeLow >> 24);
		encodeLow <<= 8;
	}

	return static_cast<size_t>(outData - outStart);
}
