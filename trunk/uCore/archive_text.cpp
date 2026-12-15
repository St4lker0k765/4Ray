#include "stdafx.h"
#include "archive_text.h"

namespace
{
	enum etoken : int
	{
		TK_AND = 257,
		TK_BREAK = 258,
		TK_DO = 259,
		TK_ELSE = 260,
		TK_ELSEIF = 261,
		TK_END = 262,
		TK_FALSE = 263,
		TK_FOR = 264,
		TK_FUNCTION = 265,
		TK_IF = 266,
		TK_IN = 267,
		TK_LOCAL = 268,
		TK_NIL = 269,
		TK_NOT = 270,
		TK_OR = 271,
		TK_REPEAT = 272,
		TK_RETURN = 273,
		TK_THEN = 274,
		TK_TRUE = 275,
		TK_UNTIL = 276,
		TK_WHILE = 277,
		TK_NAME = 278,
		TK_CONCAT = 279,
		TK_DOTS = 280,
		TK_EQ = 281,
		TK_GE = 282,
		TK_LE = 283,
		TK_NE = 284,
		TK_NUMBER = 285,
		TK_STRING = 286,
		TK_EOS = 287,
	};

	struct lex_string
	{
		const char* buffer = nullptr;
		u16 buffsize = 0;
	};

	union sem_info
	{
		double num;
		lex_string str;
		u32 sub;
		sem_info() : num(0.0) {}
	};

	struct token_t
	{
		etoken token = TK_EOS;
		sem_info seminfo{};
	};

	struct input_stream
	{
		const char* data = nullptr;
		int size = 0;
		const char* name = nullptr;
	};

	struct lex_state
	{
		int current = -1;
		int linenumber = 1;
		int lastline = 1;
		int nestlevel = 0;
		token_t cur{};
		token_t nxt{};
		input_stream input{};
		lex_string string{};
		char buff[256]{};
		u_hvector<archive_text_internal::entry, 256, allocator_t, u32>* entries = nullptr;

		void next()
		{
			if (input.size <= 0)
			{
				--input.size;
				current = -1;
			}
			else
			{
				--input.size;
				current = static_cast<unsigned char>(*input.data++);
			}
		}
	};

	void inclinenumber(lex_state* ls)
	{
		ls->next();
		R_ASSERT(ls->linenumber < 0x7FFFFFFF);
		++ls->linenumber;
	}

	void txtX_lexerror(lex_state* ls, const char* msg, int token)
	{
		char near_buf[128]{};
		if (token == TK_EOS)
			std::snprintf(near_buf, sizeof(near_buf), "<eof>");
		else if (token == TK_NUMBER || token == TK_NAME || token == TK_STRING)
			std::snprintf(near_buf, sizeof(near_buf), "%.*s", static_cast<int>(ls->string.buffsize), ls->string.buffer ? ls->string.buffer : "");
		else
			std::snprintf(near_buf, sizeof(near_buf), "%c", token);
		debug::fatal("SYNTAX ERROR: %s:%d: %s near `%s'", ls->input.name ? ls->input.name : "", ls->linenumber, msg, near_buf);
	}

	int txtO_str2d(const char* s, double* result)
	{
		static _locale_t c_loc = _create_locale(LC_NUMERIC, "C");
		char* endptr = nullptr;
		const double v = _strtod_l(s, &endptr, c_loc);
		if (endptr == s)
			return 0;
		while (std::isspace(static_cast<unsigned char>(*endptr)))
			++endptr;
		if (*endptr)
			return 0;
		*result = v;
		return 1;
	}

	void read_numeral(lex_state* ls, int comma, sem_info* seminfo)
	{
		u32 l = 0;
		if (comma)
			ls->buff[l++] = '.';
		while (std::isdigit(ls->current))
		{
			R_ASSERT(l < sizeof(ls->buff));
			ls->buff[l++] = static_cast<char>(ls->current);
			ls->next();
		}
		if (ls->current == '.')
		{
			R_ASSERT(l < sizeof(ls->buff));
			ls->buff[l++] = '.';
			ls->next();
			if (ls->current == '.')
			{
				ls->buff[l++] = '.';
				ls->next();
				ls->buff[l] = '\0';
				txtX_lexerror(ls, "ambiguous syntax (decimal point x string concatenation)", TK_NUMBER);
			}
		}
		while (std::isdigit(ls->current))
		{
			R_ASSERT(l < sizeof(ls->buff));
			ls->buff[l++] = static_cast<char>(ls->current);
			ls->next();
		}
		if (ls->current == 'e' || ls->current == 'E')
		{
			R_ASSERT(l < sizeof(ls->buff));
			ls->buff[l++] = static_cast<char>(ls->current);
			ls->next();
			if (ls->current == '+' || ls->current == '-')
			{
				R_ASSERT(l < sizeof(ls->buff));
				ls->buff[l++] = static_cast<char>(ls->current);
				ls->next();
			}
			while (std::isdigit(ls->current))
			{
				R_ASSERT(l < sizeof(ls->buff));
				ls->buff[l++] = static_cast<char>(ls->current);
				ls->next();
			}
		}
		R_ASSERT(l < sizeof(ls->buff));
		ls->buff[l] = '\0';
		if (!txtO_str2d(ls->buff, &seminfo->num))
			txtX_lexerror(ls, "malformed number", TK_NUMBER);
	}

	void read_string(lex_state* ls, int del, sem_info* seminfo)
	{
		ls->string.buffer = ls->input.data - 1;
		ls->string.buffsize = 1;
		ls->next();
		while (ls->current != del)
		{
			if (ls->current == -1)
				txtX_lexerror(ls, "unfinished string", TK_EOS);
			else if (ls->current == '\n')
				txtX_lexerror(ls, "unfinished string", TK_STRING);

			++ls->string.buffsize;
			if (ls->current == '\\')
			{
				ls->next();
				if (ls->current == del || ls->current == '\\')
				{
					++ls->string.buffsize;
					ls->next();
				}
			}
			else
			{
				ls->next();
			}
		}
		++ls->string.buffsize;
		seminfo->str = ls->string;
		ls->next();
	}

	etoken txtX_lex(lex_state* ls, sem_info* seminfo)
	{
		for (;;)
		{
			switch (ls->current)
			{
			case -1:
				return TK_EOS;
			case '\n':
				inclinenumber(ls);
				continue;
			case '"':
			case '\'':
				read_string(ls, ls->current, seminfo);
				return TK_STRING;
			case '-':
				ls->next();
				if (ls->current != '-')
					return static_cast<etoken>('-');
				ls->next();
				if (ls->current == '[')
				{
					ls->next();
					if (ls->current == '[')
					{
						ls->next();
						while (ls->current != -1)
						{
							if (ls->current == '\n')
								inclinenumber(ls);
							else if (ls->current == ']')
							{
								ls->next();
								if (ls->current == ']')
								{
									ls->next();
									break;
								}
							}
							else
							{
								ls->next();
							}
						}
						continue;
					}
				}
				while (ls->current != '\n' && ls->current != -1)
					ls->next();
				continue;
			case '.':
				ls->next();
				if (ls->current == '.')
				{
					ls->next();
					if (ls->current == '.')
					{
						ls->next();
						return TK_DOTS;
					}
					return TK_CONCAT;
				}
				if (!std::isdigit(ls->current))
					return static_cast<etoken>('.');
				read_numeral(ls, 1, seminfo);
				return TK_NUMBER;
			case '/':
				ls->next();
				if (ls->current == '/')
				{
					while (ls->current != '\n' && ls->current != -1)
						ls->next();
					continue;
				}
				if (ls->current == '*')
				{
					ls->next();
					while (ls->current != -1)
					{
						if (ls->current == '\n')
							inclinenumber(ls);
						else if (ls->current == '*')
						{
							ls->next();
							if (ls->current == '/')
							{
								ls->next();
								break;
							}
						}
						else
						{
							ls->next();
						}
					}
					continue;
				}
				return static_cast<etoken>('/');
			case '<':
				ls->next();
				if (ls->current != '=')
					return static_cast<etoken>('<');
				ls->next();
				return TK_LE;
			case '=':
				ls->next();
				if (ls->current != '=')
					return static_cast<etoken>('=');
				ls->next();
				return TK_EQ;
			case '>':
				ls->next();
				if (ls->current != '=')
					return static_cast<etoken>('>');
				ls->next();
				return TK_GE;
			case '[':
				ls->next();
				if (ls->current == '"')
				{
					read_string(ls, '"', seminfo);
					if (ls->current != ']')
						txtX_lexerror(ls, "] expected", TK_STRING);
					ls->next();
					return TK_STRING;
				}
				if (ls->current == '[')
				{
					txtX_lexerror(ls, "long strings [[...]] are not supported", TK_STRING);
					return TK_STRING;
				}
				return static_cast<etoken>('[');
			case '~':
				ls->next();
				if (ls->current != '=')
					return static_cast<etoken>('~');
				ls->next();
				return TK_NE;
			default:
				if (std::isspace(ls->current))
				{
					ls->next();
					continue;
				}
				if (std::isdigit(ls->current))
				{
					read_numeral(ls, 0, seminfo);
					return TK_NUMBER;
				}
				if (std::isalpha(ls->current) || ls->current == '_')
				{
					ls->string.buffer = ls->input.data - 1;
					ls->string.buffsize = 0;
					do
					{
						++ls->string.buffsize;
						ls->next();
					} while (std::isalnum(ls->current) || ls->current == '_');
					seminfo->str = ls->string;
					if (ls->string.buffsize == 14 && std::strncmp(ls->string.buffer, "create_section", 14) == 0)
						continue;
					return TK_NAME;
				}
				const int c = ls->current;
				if (std::iscntrl(c))
				{
					char buf[64]{};
					std::snprintf(buf, sizeof(buf), "char(%d)", c);
					debug::fatal("SYNTAX ERROR: %s:%d: invalid control char near `%s'", ls->input.name ? ls->input.name : "", ls->linenumber, buf);
				}
				ls->next();
				return static_cast<etoken>(c);
			}
		}
	}

	void readnext(lex_state* ls)
	{
		ls->lastline = ls->linenumber;
		ls->cur = ls->nxt;
		ls->nxt.token = txtX_lex(ls, &ls->nxt.seminfo);
	}

	u32 readchunk(lex_state* ls);

	u32 readsub(lex_state* ls)
	{
		u32 count = 0;
		for (;;)
		{
			while (ls->nxt.token == ',')
				readnext(ls);
			if (ls->nxt.token == '}' || ls->nxt.token == TK_EOS)
				break;
			count += readchunk(ls);
		}
		readnext(ls);
		return count;
	}

	u32 readchunk(lex_state* ls)
	{
		const u32 idx = static_cast<u32>(ls->entries->size());
		ls->entries->push_back(archive_text_internal::entry{});
		archive_text_internal::entry e;
		readnext(ls);
		if (ls->cur.token == TK_EOS)
			return 0;

		if (ls->nxt.token == '=')
		{
			if (ls->cur.token == TK_NAME)
				e.assign_key(ls->string.buffer, ls->string.buffsize);
			else if (ls->cur.token == TK_STRING)
				e.assign_key(ls->string.buffer + 1, ls->string.buffsize - 2);
			else
				txtX_lexerror(ls, "KEY: expected one of the: TK_NAME, TK_STRING", ls->cur.token);
			readnext(ls);
			readnext(ls);
		}
		else
		{
			e.assign_key("NOKEY", 5);
		}

		u32 consumed = 1;
		if (ls->cur.token == '-')
		{
			readnext(ls);
			if (ls->cur.token != TK_NUMBER)
				txtX_lexerror(ls, "number expected after '-'", TK_NUMBER);
			e.assign_num(-ls->cur.seminfo.num);
		}
		else if (ls->cur.token == '{')
		{
			e.type = archive_text_internal::eentry_type_sub;
			const u32 sub = readsub(ls);
			e.subvalue = sub;
			consumed = sub + 1;
		}
		else if (ls->cur.token == TK_NAME)
		{
			e.assign_str(ls->string.buffer, ls->string.buffsize);
		}
		else if (ls->cur.token == TK_STRING)
		{
			e.assign_str(ls->string.buffer + 1, ls->string.buffsize - 2);
		}
		else if (ls->cur.token == TK_NUMBER)
		{
			e.assign_num(ls->cur.seminfo.num);
		}
		else
		{
			txtX_lexerror(ls, "VALUE: expected one of the: {, TK_NAME, TK_STRING, TK_NUMBER", ls->cur.token);
		}

		(*ls->entries)[idx] = e;
		return consumed;
	}
}

UCORE_API void parse_file(const char* name, const gtl::intrusive_ptr<vfs::ireader>& file, u_hvector<archive_text_internal::entry, 256, allocator_t, u32>& entries)
{
	if (!file)
		return;
	lex_state state;
	state.entries = &entries;
	state.input.name = name;
	state.input.data = reinterpret_cast<const char*>(file->data());
	state.input.size = static_cast<int>(file->length()) - 1;
	if (file->length() == 0)
		state.current = -1;
	else
	{
		state.current = static_cast<unsigned char>(*state.input.data);
		++state.input.data;
	}

	readnext(&state);
	while (state.nxt.token != '}' && state.nxt.token != TK_EOS)
	{
		if (state.nxt.token == ',')
			readnext(&state);
		else
			readchunk(&state);
	}
	readnext(&state);
	R_ASSERT2(state.cur.token == TK_EOS, "<eof> expected");
}

void archive_text_impl::destroy_me()
{
	archive_text_impl* self = this;
	u_delete(self);
}

UCORE_API ARCHIVE_PTR create_archive_text(const char* file_name)
{
	archive_text_impl* obj = u_new<archive_text_impl>();
	obj->construct(file_name);
	return obj;
}

ARCHIVE_PTR create_archive_text(u32 subsection_idx, archive_text_internal::text_data* data)
{
	archive_text_impl* obj = u_new<archive_text_impl>();
	obj->construct(subsection_idx, data);
	return obj;
}
