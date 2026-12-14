#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>

#pragma comment(lib, "dbghelp.lib")

struct SectionInfo {
    std::string name;
    uint32_t va;
    uint32_t vsize;
    uint32_t raw_off;
    uint32_t raw_size;
    uint32_t chars;
};

struct ExportInfo {
    std::string name;
    uint32_t ordinal;
    uint32_t rva;
    std::string sec_name;
    bool is_code;
    bool forwarded;
};

struct PEImage {
    std::vector<uint8_t> bytes;
    uint64_t image_base = 0;
    std::vector<SectionInfo> sections;
    std::map<std::string, ExportInfo> exports;
    std::set<uint32_t> export_rvas;

    bool load(const char* path) {
        FILE* f = fopen(path, "rb");
        if (!f) return false;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        bytes.resize(sz);
        fread(bytes.data(), 1, sz, f);
        fclose(f);

        if (bytes.size() < sizeof(IMAGE_DOS_HEADER)) return false;
        auto* dos = (const IMAGE_DOS_HEADER*)bytes.data();
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
        auto* nt = (const IMAGE_NT_HEADERS64*)(bytes.data() + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
        image_base = nt->OptionalHeader.ImageBase;

        auto* sec = IMAGE_FIRST_SECTION(nt);
        for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
            char nm[9] = {};
            memcpy(nm, sec[i].Name, 8);
            SectionInfo si;
            si.name = nm;
            si.va = sec[i].VirtualAddress;
            si.vsize = sec[i].Misc.VirtualSize;
            si.raw_off = sec[i].PointerToRawData;
            si.raw_size = sec[i].SizeOfRawData;
            si.chars = sec[i].Characteristics;
            sections.push_back(si);
        }

        auto exp_dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        if (exp_dir.VirtualAddress && exp_dir.Size) {
            uint32_t exp_off = rva_to_off(exp_dir.VirtualAddress);
            if (exp_off) {
                auto* ed = (const IMAGE_EXPORT_DIRECTORY*)(bytes.data() + exp_off);
                auto* names = (const uint32_t*)(bytes.data() + rva_to_off(ed->AddressOfNames));
                auto* ords = (const uint16_t*)(bytes.data() + rva_to_off(ed->AddressOfNameOrdinals));
                auto* funcs = (const uint32_t*)(bytes.data() + rva_to_off(ed->AddressOfFunctions));
                for (uint32_t i = 0; i < ed->NumberOfNames; ++i) {
                    const char* ename = (const char*)(bytes.data() + rva_to_off(names[i]));
                    uint16_t ord_idx = ords[i];
                    uint32_t rva = funcs[ord_idx];
                    ExportInfo ei;
                    ei.name = ename;
                    ei.ordinal = ed->Base + ord_idx;
                    ei.rva = rva;
                    ei.forwarded = (rva >= exp_dir.VirtualAddress && rva < exp_dir.VirtualAddress + exp_dir.Size);
                    const SectionInfo* s = find_sec(rva);
                    ei.sec_name = s ? s->name : "?";
                    ei.is_code = s ? ((s->chars & IMAGE_SCN_CNT_CODE) != 0 || s->name == ".text") : false;
                    exports[ei.name] = ei;
                    export_rvas.insert(rva);
                }
            }
        }
        return true;
    }

    const SectionInfo* find_sec(uint32_t rva) const {
        for (const auto& s : sections) {
            uint32_t lim = (std::max)(s.vsize, s.raw_size);
            if (rva >= s.va && rva < s.va + lim) return &s;
        }
        return nullptr;
    }

    uint32_t rva_to_off(uint32_t rva) const {
        const SectionInfo* s = find_sec(rva);
        if (!s) return 0;
        uint32_t delta = rva - s->va;
        if (delta >= s->raw_size) return 0;
        return s->raw_off + delta;
    }

    bool read_u64(uint32_t rva, uint64_t& out) const {
        uint32_t off = rva_to_off(rva);
        if (!off || off + 8 > bytes.size()) return false;
        memcpy(&out, bytes.data() + off, 8);
        return true;
    }
};

struct FieldRec {
    std::string name;
    uint32_t offset;
    uint64_t size;
    bool is_base;
};

struct UdtRec {
    std::string name;
    uint64_t size = 0;
    std::vector<FieldRec> fields;
};

struct PdbContext {
    HANDLE hProc = nullptr;
    DWORD64 base = 0;
    std::map<std::string, UdtRec> udts;
    std::set<uint32_t> rdata_sym_rvas;

    std::string resolve_rva(uint32_t rva, uint64_t* disp_out = nullptr, uint32_t* size_out = nullptr) const {
        char buf[sizeof(SYMBOL_INFO) + MAX_SYM_NAME] = {};
        auto* si = (SYMBOL_INFO*)buf;
        si->SizeOfStruct = sizeof(SYMBOL_INFO);
        si->MaxNameLen = MAX_SYM_NAME;
        DWORD64 disp = 0;
        if (SymFromAddr(hProc, base + rva, &disp, si)) {
            if (disp_out) *disp_out = disp;
            if (size_out) *size_out = si->Size;
            return si->Name;
        }
        return "";
    }

    void collect_symbols(const PEImage& pe) {
        struct Ctx { const PdbContext* self; const PEImage* pe; std::set<uint32_t>* rvas; };
        Ctx ctx{ this, &pe, &rdata_sym_rvas };
        SymEnumSymbols(hProc, base, "*", [](PSYMBOL_INFO p, ULONG, PVOID user) -> BOOL {
            auto* c = (Ctx*)user;
            uint32_t rva = (uint32_t)(p->Address - c->self->base);
            const SectionInfo* s = c->pe->find_sec(rva);
            if (s && s->name == ".rdata") {
                c->rvas->insert(rva);
            }
            return TRUE;
        }, &ctx);
    }

    void collect_udts() {
        struct RawType { std::string name; ULONG idx; };
        std::vector<RawType> raw;
        SymEnumTypes(hProc, base, [](PSYMBOL_INFO p, ULONG, PVOID user) -> BOOL {
            auto* vec = (std::vector<RawType>*)user;
            if (p->Name && p->Name[0]) {
                vec->push_back({ p->Name, p->TypeIndex });
            }
            return TRUE;
        }, &raw);

        for (const auto& rt : raw) {
            DWORD tag = 0;
            SymGetTypeInfo(hProc, base, rt.idx, TI_GET_SYMTAG, &tag);
            if (tag != 11 /*SymTagUDT*/) continue;
            ULONG64 sz = 0;
            SymGetTypeInfo(hProc, base, rt.idx, TI_GET_LENGTH, &sz);
            if (sz == 0) continue;

            DWORD count = 0;
            SymGetTypeInfo(hProc, base, rt.idx, TI_GET_CHILDRENCOUNT, &count);
            std::vector<FieldRec> fields;
            if (count > 0 && count < 2048) {
                std::vector<uint8_t> fcbuf(sizeof(TI_FINDCHILDREN_PARAMS) + count * sizeof(ULONG), 0);
                auto* fc = (TI_FINDCHILDREN_PARAMS*)fcbuf.data();
                fc->Count = count;
                if (SymGetTypeInfo(hProc, base, rt.idx, TI_FINDCHILDREN, fc)) {
                    for (DWORD i = 0; i < count; ++i) {
                        ULONG cid = fc->ChildId[i];
                        DWORD ctag = 0;
                        SymGetTypeInfo(hProc, base, cid, TI_GET_SYMTAG, &ctag);
                        if (ctag == 7 /*SymTagData*/ || ctag == 18 /*SymTagBaseClass*/) {
                            DWORD off = 0;
                            if (ctag == 7) {
                                DWORD dk = 0;
                                if (SymGetTypeInfo(hProc, base, cid, TI_GET_DATAKIND, &dk) && dk != 7 /*DataIsMember*/)
                                    continue;
                                if (!SymGetTypeInfo(hProc, base, cid, TI_GET_OFFSET, &off))
                                    continue;
                            } else {
                                SymGetTypeInfo(hProc, base, cid, TI_GET_OFFSET, &off);
                            }
                            WCHAR* wname = nullptr;
                            SymGetTypeInfo(hProc, base, cid, TI_GET_SYMNAME, &wname);
                            char cname[512] = {};
                            if (wname) {
                                WideCharToMultiByte(CP_UTF8, 0, wname, -1, cname, sizeof(cname), nullptr, nullptr);
                                LocalFree(wname);
                            }
                            DWORD tid = 0;
                            ULONG64 fsz = 0;
                            if (ctag == 18) {
                                SymGetTypeInfo(hProc, base, cid, TI_GET_LENGTH, &fsz);
                                if (!fsz && SymGetTypeInfo(hProc, base, cid, TI_GET_TYPEID, &tid) && tid)
                                    SymGetTypeInfo(hProc, base, tid, TI_GET_LENGTH, &fsz);
                            } else {
                                if (SymGetTypeInfo(hProc, base, cid, TI_GET_TYPEID, &tid) && tid)
                                    SymGetTypeInfo(hProc, base, tid, TI_GET_LENGTH, &fsz);
                            }
                            fields.push_back({ cname, off, fsz, ctag == 18 });
                        }
                    }
                }
            }

            auto it = udts.find(rt.name);
            if (it == udts.end() || fields.size() > it->second.fields.size()) {
                udts[rt.name] = { rt.name, sz, std::move(fields) };
            }
        }
    }
};

static bool is_system_udt(const std::string& n) {
    if (n.rfind("std::", 0) == 0 || n.rfind("_", 0) == 0 || n.rfind("tag", 0) == 0) return true;
    if (n.rfind("IMAGE_", 0) == 0 || n.rfind("WIN32_", 0) == 0 || n.rfind("RTL_", 0) == 0) return true;
    if (n.rfind("OSVERSION", 0) == 0 || n.rfind(" Concurrency::", 0) == 0) return true;
    if (n.find("<unnamed") != std::string::npos || n.find("__crt") != std::string::npos) return true;
    return false;
}

static std::vector<std::string> read_vtable(const PEImage& pe, const PdbContext& pdb, uint32_t start_rva) {
    std::vector<std::string> slots;
    for (uint32_t i = 0; i < 200; ++i) {
        uint32_t cur_rva = start_rva + i * 8;
        if (i > 0 && (pe.export_rvas.count(cur_rva) || pdb.rdata_sym_rvas.count(cur_rva))) {
            break;
        }
        uint64_t val = 0;
        if (!pe.read_u64(cur_rva, val)) break;
        if (val < pe.image_base) break;
        uint32_t target_rva = (uint32_t)(val - pe.image_base);
        const SectionInfo* ts = pe.find_sec(target_rva);
        if (!ts || !((ts->chars & IMAGE_SCN_CNT_CODE) || ts->name == ".text")) break;
        uint64_t disp = 0;
        std::string sym = pdb.resolve_rva(target_rva, &disp);
        if (disp != 0 && !sym.empty()) {
            char tmp[64];
            sprintf(tmp, "+0x%llX", (unsigned long long)disp);
            sym += tmp;
        }
        slots.push_back(sym);
    }
    return slots;
}

int main(int argc, char** argv) {
    if (argc < 5) {
        printf("Usage: audit_abi <orig.dll> <orig.pdb> <new.dll> <new.pdb>\n");
        return 1;
    }

    PEImage peOrig, peNew;
    if (!peOrig.load(argv[1])) { printf("Failed to load orig dll: %s\n", argv[1]); return 1; }
    if (!peNew.load(argv[3])) { printf("Failed to load new dll: %s\n", argv[3]); return 1; }

    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_EXACT_SYMBOLS);
    // Use two distinct pseudo-handles for DbgHelp sessions
    HANDLE hOrig = (HANDLE)0x1111;
    HANDLE hNew = (HANDLE)0x2222;
    SymInitialize(hOrig, nullptr, FALSE);
    SymInitialize(hNew, nullptr, FALSE);

    PdbContext pdbOrig{ hOrig, 0x100000000ULL };
    PdbContext pdbNew{ hNew, 0x200000000ULL };

    if (!SymLoadModuleEx(hOrig, nullptr, argv[2], nullptr, pdbOrig.base, 0x4000000, nullptr, 0)) {
        printf("SymLoadModuleEx orig pdb failed: %lu\n", GetLastError());
        return 1;
    }
    if (!SymLoadModuleEx(hNew, nullptr, argv[4], nullptr, pdbNew.base, 0x4000000, nullptr, 0)) {
        printf("SymLoadModuleEx new pdb failed: %lu\n", GetLastError());
        return 1;
    }

    pdbOrig.collect_symbols(peOrig);
    pdbNew.collect_symbols(peNew);

    printf("=== 1. EXPORT TABLE AUDIT (orig=%zu, new=%zu) ===\n", peOrig.exports.size(), peNew.exports.size());
    int missing_exp = 0, kind_mismatch = 0, data_size_mismatch = 0;
    for (const auto& kv : peOrig.exports) {
        const auto& eo = kv.second;
        auto it = peNew.exports.find(eo.name);
        if (it == peNew.exports.end()) {
            printf("  [MISSING EXPORT] %s (orig is_code=%d sec=%s)\n", eo.name.c_str(), eo.is_code, eo.sec_name.c_str());
            missing_exp++;
            continue;
        }
        const auto& en = it->second;
        if (eo.is_code != en.is_code) {
            printf("  [CODE/DATA MISMATCH] %s: orig(code=%d,%s) vs new(code=%d,%s)\n",
                eo.name.c_str(), eo.is_code, eo.sec_name.c_str(), en.is_code, en.sec_name.c_str());
            kind_mismatch++;
        } else if (!eo.is_code && eo.name.rfind("??_7", 0) != 0) {
            uint64_t do1 = 0, dn1 = 0;
            uint32_t so = 0, sn = 0;
            std::string symo = pdbOrig.resolve_rva(eo.rva, &do1, &so);
            std::string symn = pdbNew.resolve_rva(en.rva, &dn1, &sn);
            if (so && sn && so != sn) {
                printf("  [DATA SIZE MISMATCH] %s (%s): orig=%u vs new=%u\n",
                    eo.name.c_str(), symo.c_str(), so, sn);
                data_size_mismatch++;
            } else {
                printf("  [DATA EXPORT INFO] %s (%s): orig_sz=%u (%s) new_sz=%u (%s)\n",
                    eo.name.c_str(), symo.c_str(), so, eo.sec_name.c_str(), sn, en.sec_name.c_str());
            }
        }
    }
    printf("Exports summary: missing=%d, code/data_mismatch=%d, data_size_mismatch=%d\n\n",
        missing_exp, kind_mismatch, data_size_mismatch);

    printf("=== 2. VTABLE AUDIT ===\n");
    int vtbl_mismatches = 0;
    for (const auto& kv : peOrig.exports) {
        if (kv.first.rfind("??_7", 0) != 0) continue;
        auto it = peNew.exports.find(kv.first);
        if (it == peNew.exports.end()) continue;
        auto vo = read_vtable(peOrig, pdbOrig, kv.second.rva);
        auto vn = read_vtable(peNew, pdbNew, it->second.rva);
        std::string vname = pdbOrig.resolve_rva(kv.second.rva);
        bool diff = (vo.size() != vn.size());
        size_t m = (std::min)(vo.size(), vn.size());
        for (size_t i = 0; i < m; ++i) {
            if (vo[i] != vn[i]) {
                // Ignore purecall spelling differences like _purecall vs purecall
                if (vo[i].find("purecall") != std::string::npos && vn[i].find("purecall") != std::string::npos)
                    continue;
                // Ignore vector vs scalar deleting destructor naming
                if (vo[i].find("deleting destructor'") != std::string::npos && vn[i].find("deleting destructor'") != std::string::npos)
                    continue;
                diff = true;
            }
        }
        if (diff) {
            vtbl_mismatches++;
            printf("  [VTABLE DIFF] %s (%s): orig_slots=%zu new_slots=%zu\n",
                kv.first.c_str(), vname.c_str(), vo.size(), vn.size());
            size_t mx = (std::max)(vo.size(), vn.size());
            for (size_t i = 0; i < mx; ++i) {
                const char* so = i < vo.size() ? vo[i].c_str() : "<NONE>";
                const char* sn = i < vn.size() ? vn[i].c_str() : "<NONE>";
                const char* mark = (strcmp(so, sn) == 0) ? "  " : "!!";
                printf("    %s [+0x%02zX] orig='%s' | new='%s'\n", mark, i * 8, so, sn);
            }
        } else {
            printf("  [VTABLE OK] %s (%s): %zu slots match\n", kv.first.c_str(), vname.c_str(), vo.size());
        }
    }
    printf("Vtables summary: %d mismatched vtables\n\n", vtbl_mismatches);

    printf("=== 3. UDT (CLASS/STRUCT) LAYOUT AUDIT ===\n");
    pdbOrig.collect_udts();
    pdbNew.collect_udts();
    printf("Collected UDTs: orig=%zu, new=%zu\n", pdbOrig.udts.size(), pdbNew.udts.size());
    int udt_size_diff = 0, udt_field_diff = 0, udt_missing = 0;
    for (const auto& kv : pdbOrig.udts) {
        if (is_system_udt(kv.first)) continue;
        const auto& uo = kv.second;
        auto it = pdbNew.udts.find(kv.first);
        if (it == pdbNew.udts.end()) {
            udt_missing++;
            continue;
        }
        const auto& un = it->second;
        if (uo.size != un.size) {
            udt_size_diff++;
            printf("  [UDT SIZE MISMATCH] %s: orig=%llu vs new=%llu\n",
                kv.first.c_str(), (unsigned long long)uo.size, (unsigned long long)un.size);
            printf("    ORIG fields (%zu):\n", uo.fields.size());
            for (const auto& f : uo.fields)
                printf("      +0x%03X (%3llu) %s%s\n", f.offset, (unsigned long long)f.size, f.is_base ? "[base] " : "", f.name.c_str());
            printf("    NEW fields (%zu):\n", un.fields.size());
            for (const auto& f : un.fields)
                printf("      +0x%03X (%3llu) %s%s\n", f.offset, (unsigned long long)f.size, f.is_base ? "[base] " : "", f.name.c_str());
            continue;
        }
        // Check field offsets by name
        std::map<std::string, const FieldRec*> nmap;
        for (const auto& f : un.fields) nmap[f.name] = &f;
        bool fdiff = false;
        for (const auto& fo : uo.fields) {
            auto fit = nmap.find(fo.name);
            if (fit != nmap.end()) {
                if (fit->second->offset != fo.offset || fit->second->size != fo.size) {
                    fdiff = true;
                    break;
                }
            }
        }
        if (fdiff) {
            udt_field_diff++;
            printf("  [UDT FIELD OFFSET/SIZE MISMATCH] %s (sizeof=%llu):\n",
                kv.first.c_str(), (unsigned long long)uo.size);
            for (const auto& fo : uo.fields) {
                auto fit = nmap.find(fo.name);
                if (fit == nmap.end()) {
                    printf("    ?  orig +0x%03X (%3llu) %s (not in new by same name)\n",
                        fo.offset, (unsigned long long)fo.size, fo.name.c_str());
                } else if (fit->second->offset != fo.offset || fit->second->size != fo.size) {
                    printf("    !! %s: orig +0x%03X (%llu) vs new +0x%03X (%llu)\n",
                        fo.name.c_str(), fo.offset, (unsigned long long)fo.size,
                        fit->second->offset, (unsigned long long)fit->second->size);
                }
            }
        }
    }
    printf("UDT summary: size_mismatch=%d, field_mismatch=%d, orig_only_non_sys=%d\n",
        udt_size_diff, udt_field_diff, udt_missing);

    return 0;
}
