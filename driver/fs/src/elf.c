#include "fs/elf.h"
#include "srv/vfs.h"
#include "fs/lib.h"
#include "arch/lib.h"
#include "common/log.h"
#include "kernel/memory.h"
#include "kernel/thread.h"

#include "lib/string.h"

#define CLEAN_MEM __attribute__((cleanup(free_mem)))

#define ELF_MAGIC {0x7f, 'E', 'L', 'F'}

#define SYM_ABS             0xfff1

#define INSTRUCTION_SET_ARM 0x28

#define LITTLE_ENDIAN       0x01

#define WORD_SIZE_32        0x01

#define ELF_BUF_SIZE        512

#define LIST_HDR_IDX        0
#define LIST_TEXT_IDX       1
#define LIST_GOT_IDX        2
#define LIST_DATA_IDX       3
#define LIST_DYN_IDX        4

#define PIC_BASE_LIB_MAX    8

#define LIB_GOT_START       "LIB_GOT_START"
#define LIB_GOT_END         "LIB_GOT_END"

#define EXE_GOT_START       "EXE_GOT_START"
#define EXE_GOT_END         "EXE_GOT_END"

#define PIC_BASE            "_PIC_BASE"

#define DT_NEEDED           0x01

#define LIB_PATH            "/lib/"

#define STR_HEADER_KEY      "str_h"
#define SEC_HEADER_KEY      "sec_h"

#define SYM_BIND(_info)     ((_info) >> 0x04)
#define SYM_TYPE(_info)     ((_info) &  0x0F)

typedef struct elf_header_t {
    uint8_t        magic[4];
    uint8_t        word_size;
    uint8_t        endianness;
    uint8_t        header_version;
    uint8_t        abi;
    uint32_t       padding[2];
    uint16_t       type;
    uint16_t       instruction_set;
    uint32_t       elf_version;
    uint32_t       entry_offset;
    uint32_t       program_header_offset;
    uint32_t       section_header_offset;
    uint32_t       flags;
    uint16_t       header_size;
    uint16_t       program_header_entry_size;
    uint16_t       program_header_entries;
    uint16_t       section_header_entry_size;
    uint16_t       section_header_entries;
    uint16_t       string_section_header_idx;
} __attribute__((packed)) elf_header;

typedef enum elf_type_t {
    ELF_TYPE_NULL   = 0x00,
    ELF_TYPE_RELOC  = 0x01,
    ELF_TYPE_EXEC   = 0x02,
    ELF_TYPE_SHARED = 0x03,
    ELF_TYPE_CORE   = 0x04,
} elf_type;

typedef struct program_header_t {
    uint32_t       type;
    uint32_t       p_offset;
    uint32_t       p_vaddr;
    uint32_t       p_paddr;
    uint32_t       p_filesz;
    uint32_t       p_memsz;
    uint32_t       flags;
    uint32_t       alignment;
} __attribute__((packed)) program_header;

typedef enum segment_type_t {
    SEG_NULL        = 0x00,
    SEG_LOAD        = 0x01,
    SEG_DYNAMIC     = 0x02,
    SEG_INTERP      = 0x03,
    SEG_NOTE        = 0x04,
} segment_type;

typedef enum segment_flags_t {
    FLAG_EXECUTABLE = (1 << 0),
    FLAG_WRITABLE   = (1 << 1),
    FLAG_READABLE   = (1 << 2),
} segment_flags;

typedef enum symbol_type_t {
    SYM_NONE        = 0x00,
    SYM_OBJECT      = 0x01,
    SYM_FUNC        = 0x02,
    SYM_SECTION     = 0x03,
    SYM_FILE        = 0x04,
} symbol_type;

typedef enum symbol_bind_t {
    SYM_LOCAL       = 0x00,
    SYM_GLOBAL      = 0x01,
    SYM_WEAK        = 0x02,
} symbol_bind;

typedef struct section_header_t {
    uint32_t      name;
    uint32_t      type;
    uint32_t      flags;
    uint32_t      addr;
    uint32_t      offset;
    uint32_t      size;
    uint32_t      link;
    uint32_t      info;
    uint32_t      addralign;
    uint32_t      entsize;
} __attribute__((packed)) section_header;

typedef struct symbol_t {
    uint32_t      name;
    uint32_t      value;
    uint32_t      size;
    uint8_t       info;
    uint8_t       other;
    uint16_t      shndx;
} __attribute__((packed)) symbol;

typedef struct cb_ctx_t {
    int             fd;
    elf_header      *elf;
    const void      *param;
    void            *ret;
    list_ifc        *cache;
} __attribute__((packed)) cb_ctx;

typedef struct program_ctx_t {
    uint32_t         vaddr;
    uint32_t         size;
    uint8_t          data[];
} __attribute__((packed)) program_ctx;

typedef struct got_data_t {
    const char      *sym;
    uint32_t         sym_idx;
    uint32_t         start;
    uint32_t         end;
} __attribute__((packed)) got_data;

typedef struct dynamic_entry_t {
    uint32_t      tag;
    uint32_t      value;
} __attribute__((packed)) dynamic_entry;

typedef struct rel_dyn_entry_t {
    uint32_t      offset;
    uint32_t      info;
} __attribute__((packed)) rel_dyn_entry;


static int elf_check(const elf_header *header) {
    const char magic[] = ELF_MAGIC;
    if (!header || memcmp(header->magic, magic, sizeof(header->magic))) {
        return ELF_CHECK_ERR_MAGIC;
    }

    if (header->word_size != WORD_SIZE_32) {
        return ELF_CHECK_ERR_WORD_SIZE;
    }

    if (header->endianness != LITTLE_ENDIAN) {
        return ELF_CHECK_ERR_ENDIANNESS;
    }

    if (header->header_size != sizeof(elf_header)) {
        return ELF_CHECK_ERR_HEADER_SIZE;
    }

    if (header->instruction_set != INSTRUCTION_SET_ARM) {
        return ELF_CHECK_ERR_INSTRUCTION_SET;
    }

    return ELF_CHECK_OK;
}

static void free_mem(void *ptr) {
    if (ptr && *(void **)ptr) {
        cell_free(*(void **)ptr);
        *(void **)ptr = NULL;
    }
}

static void free_section_cache(list_ifc *cache) {
    if (!cache) return;
    int i = 0;
    while (1) {
        const void *key = cache->get_idx(cache, i);
        if (!key) break;
        const void *val = cache->get_idx(cache, i + 1);
        if (val) {
            cell_free((void *)val);
        }
        i += 2;
    }
    cache->destroy(cache, NULL);
}


static void *read_pos(int fd, int pos, int size) {
    if (!fseek(fd, pos)) {
        void *data = cell_alloc(size ? size : 1);
        if (data) {
            if (size == 0) {
                return data;
            }
            int ret = fread_all(fd, data, size);
            if (ret == size) {
                return data;
            }
            LOG_ERR("read_pos: fread_all returned %d instead of %d", ret, size);
            cell_free(data);
        } else {
            LOG_ERR("read_pos: cell_alloc failed for %d bytes", size);
        }
    } else {
        LOG_ERR("read_pos: fseek to %d failed", pos);
    }

    return NULL;
}

static section_header *str_section_get(cb_ctx *ctx, int *dynamic_alloc) {
    if (dynamic_alloc) {
        *dynamic_alloc = 0;
    }
    int pos = ctx->elf->section_header_offset + (sizeof(section_header) * ctx->elf->string_section_header_idx);

    void *data = NULL;

    if (ctx->cache) {
        unsigned idx = 0;
        const char *cname = ctx->cache->get_idx(ctx->cache, idx);

        while (cname) {
            if (!strcmp(cname, STR_HEADER_KEY)) {
                return (void *) ctx->cache->get_idx(ctx->cache, idx + 1);
            }

            idx += 2;

            cname = ctx->cache->get_idx(ctx->cache, idx);
        }
    }

    data = read_pos(ctx->fd, pos, sizeof(section_header));
    if (data) {
        if (ctx->cache) {
            ctx->cache->insert_after(ctx->cache, NULL, (void *)STR_HEADER_KEY);
            ctx->cache->insert_after(ctx->cache, NULL, data);
        } else if (dynamic_alloc) {
            *dynamic_alloc = 1;
        }
    }

    return data;
}

static void *load_section(cb_ctx *ctx, const char *name, unsigned *size);

static const char *str_lookup(cb_ctx *ctx, int offset) {
    int dynamic_alloc = 0;
    section_header *str_header = str_section_get(ctx, &dynamic_alloc);
    const char *ret_val = NULL;

    if (str_header) {
        char *buf = NULL;
        if (ctx->cache) {
            unsigned idx = 0;
            const char *cname = ctx->cache->get_idx(ctx->cache, idx);
            while (cname) {
                if (!strcmp(cname, ".shstrtab")) {
                    buf = (void *) ctx->cache->get_idx(ctx->cache, idx + 1);
                    break;
                }
                idx += 2;
                cname = ctx->cache->get_idx(ctx->cache, idx);
            }
        }

        if (!buf) {
            buf = read_pos(ctx->fd, str_header->offset, str_header->size);
            if (buf && ctx->cache) {
                ctx->cache->insert_after(ctx->cache, NULL, (void *)".shstrtab");
                ctx->cache->insert_after(ctx->cache, NULL, buf);
            }
        }

        if (buf) {
            ret_val = buf + offset;
        }

        if (dynamic_alloc) {
            cell_free(str_header);
        }
    }

    return ret_val;
}

static int load_program(program_header *program, cb_ctx *ctx) {
    if (program->type != SEG_LOAD) {
        return 0;
    }
    list_ifc *list = (void *) ctx->param;
    CLEAN_MEM char *program_buf = read_pos(ctx->fd, program->p_offset, program->p_filesz);
    if (program_buf) {
        program_ctx *p_ctx = cell_alloc(program->p_memsz + sizeof(program_ctx));
        if (p_ctx) {
            p_ctx->vaddr = program->p_vaddr;
            p_ctx->size = program->p_memsz + sizeof(program_ctx);
            memcpy(p_ctx->data, program_buf, program->p_filesz);
            LOG_DBG("load_program: vaddr 0x%x -> paddr %p (size %u)",
                    p_ctx->vaddr, p_ctx->data, p_ctx->size);
            list->insert_after(list, NULL, p_ctx);
        }
    }

    return 0;
}

static int foreach_program(int (*cb)(program_header *, cb_ctx *), cb_ctx *ctx) {
    int ret = -1;
    int program_sz = ctx->elf->program_header_entries * sizeof(program_header);
    CLEAN_MEM char *program_header_buf = read_pos(ctx->fd, ctx->elf->program_header_offset, program_sz);
    if (program_header_buf) {
        for (program_header *program = (void *) program_header_buf;
            program < (program_header *) &program_header_buf[program_sz]; ++program) {

            ret = cb(program, ctx);
            if (ret > 0) {
                break;
            }
        }
    }

    return ret;
}

static int get_section_name(section_header *section, int idx, cb_ctx *ctx) {
    int ndx = *((uint16_t *) ctx->param);

    const char *str = str_lookup(ctx, section->name);
    if (str) {
        if (ndx == idx) {
            ctx->ret = (void *)str;

            return 1;
        }
    }

    return 0;
}

static int foreach_section(int (*cb)(section_header *, int, cb_ctx *), cb_ctx *ctx) {
    int ret = -1;
    int section_sz = ctx->elf->section_header_entries * sizeof(section_header);
    char *section_header_buf = NULL;

    if (ctx->cache) {
        unsigned idx = 0;
        const char *cname = ctx->cache->get_idx(ctx->cache, idx);
        while (cname) {
            if (!strcmp(cname, SEC_HEADER_KEY)) {
                section_header_buf = (void *) ctx->cache->get_idx(ctx->cache, idx + 1);
                break;
            }
            idx += 2;
            cname = ctx->cache->get_idx(ctx->cache, idx);
        }
    }

    int dynamic_alloc = 0;
    if (!section_header_buf) {
        section_header_buf = read_pos(ctx->fd, ctx->elf->section_header_offset, section_sz);
        dynamic_alloc = 1;
        if (section_header_buf && ctx->cache) {
            ctx->cache->insert_after(ctx->cache, NULL, (void *)SEC_HEADER_KEY);
            ctx->cache->insert_after(ctx->cache, NULL, section_header_buf);
            dynamic_alloc = 0;
        }
    }

    if (section_header_buf) {
        int idx = 0;
        for (section_header *section = (void *) section_header_buf;
            section < (section_header *) &section_header_buf[section_sz]; ++section) {

            ret = cb(section, idx, ctx);
            if (ret > 0) {
                break;
            }

            idx++;
        }
        if (dynamic_alloc) {
            cell_free(section_header_buf);
        }
    }

    return ret;
}

static int section_match(section_header *section, int idx, cb_ctx *ctx) {
    (void) idx;

    const char *str = str_lookup(ctx, section->name);
    if (str) {
        if (!strcmp(ctx->param, str)) {
            section_header *found = ctx->ret;

            *found = *section;

            return 1;
        }
    }

    return 0;
}

static int find_section(cb_ctx *ctx, const char *name, section_header *section) {
    const void *orig_param = ctx->param;
    void *orig_ret = ctx->ret;

    ctx->param = name;
    ctx->ret   = section;

    int ret = foreach_section(section_match, ctx);

    ctx->param = orig_param;
    ctx->ret   = orig_ret;

    return ret;
}

static void *load_section(cb_ctx *ctx, const char *name, unsigned *size) {
    char *data = NULL;

    if (ctx->cache) {
        unsigned idx = 0;
        const char *cname = ctx->cache->get_idx(ctx->cache, idx);

        while (cname) {
            if (!strcmp(cname, name)) {
                data = (void *) ctx->cache->get_idx(ctx->cache, idx + 1);
                break;
            }

            idx += 2;

            cname = ctx->cache->get_idx(ctx->cache, idx);
        }

        if (data) {
            if (size) {
                section_header sect;
                if (find_section(ctx, name, &sect) > 0) {
                    *size = sect.size;
                }
            }
            return data;
        }
    }

    section_header sect;
    int ret = find_section(ctx, name, &sect);
    if (ret > 0) {
        data = read_pos(ctx->fd, sect.offset, sect.size);
    }

    if (data) {
        if (ctx->cache) {
            ctx->cache->insert_after(ctx->cache, NULL, (void *)name);
            ctx->cache->insert_after(ctx->cache, NULL, data);
        }

        if (size) {
            *size = sect.size;
        }
    }

    return data;
}

static const char *dynstr_lookup(cb_ctx *ctx, int offset) {
    char *sect_buf = load_section(ctx, ".dynstr", NULL);
    if (sect_buf) {
        return sect_buf + offset;
    }

    return NULL;
}

// STACK ARCHITECTURE RESOLUTION: Only checks the library entry references, zero stack-nest loops
static void *load_needed(cb_ctx *ctx, unsigned idx) {
    void *ret_lib = NULL;
    unsigned dynamic_sz = 0;
    dynamic_entry *dynamic = load_section(ctx, ".dynamic", &dynamic_sz);
    if (dynamic) {
        unsigned i = 0;
        unsigned max_entries = dynamic_sz / sizeof(dynamic_entry);
        for (unsigned j = 0; j < max_entries; j++) {
            dynamic_entry *entry = &dynamic[j];
            if (entry->tag == 0) {
                break;
            }
            if (entry->tag == DT_NEEDED) {
                if (i != idx) {
                    i++;
                    continue;
                }
                const char *symname = dynstr_lookup(ctx, entry->value);
                if (symname) {
                    uint32_t full_sz = strlen(LIB_PATH) + strlen(symname) + 1;
                    char *strbuf = cell_alloc(full_sz);
                    if (strbuf) {
                        strcpy(strbuf, LIB_PATH);
                        strcat(strbuf, symname);
                        LOG_DBG("need %s", strbuf);
                        ret_lib = (void *) elf_load_lib(strbuf);
                        cell_free(strbuf);
                        break;
                    }
                }
            }
        }
    }

    return ret_lib;
}

static const char *sym_name_lookup(cb_ctx *ctx, symbol *sym, int dynamic) {
    char *buf = load_section(ctx, dynamic ? ".dynstr" : ".strtab", NULL);
    if (buf) {
        const char *ptr = buf;
        switch (SYM_TYPE(sym->info)) {
            case SYM_NONE:
            case SYM_OBJECT:
            case SYM_FUNC:
            case SYM_FILE:
                ptr += sym->name;
                break;
            case SYM_SECTION:
                {
                    const void *orig_param = ctx->param;
                    ctx->param = &sym->shndx;
                    if (foreach_section(get_section_name, ctx) > 0) {
                        const char *ret_val = ctx->ret;
                        ctx->param = orig_param;
                        return ret_val;
                    }
                    ctx->param = orig_param;
                }
                break;
            default:
                ptr = NULL;
                break;
        }
        return ptr;
    }

    return NULL;
}

static int foreach_symbol(int (*cb)(symbol *, cb_ctx *), cb_ctx *ctx) {
    int ret = 0;
    unsigned symtab_sz = 0;
    char *symtab_buf = load_section(ctx, ".dynsym", &symtab_sz);
    if (symtab_buf) {
        for (symbol *sym = (void *) symtab_buf;
            sym < (symbol *) &symtab_buf[symtab_sz]; ++sym) {

            ret = cb(sym, ctx);
            if (ret > 0) {
                break;
            }
        }
    }

    return ret;
}

static elf_header *read_header(const char *filename, int *fd) {
    *fd = fopen(filename);
    if (*fd > 0) {
        elf_header *elf = read_pos(*fd, 0, sizeof(elf_header));
        if (elf) {
            int check = elf_check(elf);
            if (!check) {
                return elf;
            }
            LOG_ERR("read_header: elf_check failed with %d for %s", check, filename);
            cell_free(elf);
        } else {
            LOG_ERR("read_header: read_pos failed to read %d bytes for %s", sizeof(elf_header), filename);
        }

        fclose(*fd);
    } else {
        LOG_ERR("read_header: fopen failed with fd=%d for %s", *fd, filename);
    }

    return NULL;
}

static int find_sym_addr(symbol *symbol, cb_ctx *ctx) {
    const char *sym = (void *) ctx->ret;
    list_ifc *program = (void *) ctx->param;
    const lib_header  *hdr  = program->get_idx(program, LIST_HDR_IDX);
    const program_ctx *text = program->get_idx(program, LIST_TEXT_IDX);
    const program_ctx *got  = NULL;
    if (hdr) {
        const void *cthread = thread_get(NULL);
        for (int i = 0; i < hdr->pic_data.size; ++i) {
            if (hdr->pic_data.entry[i].pid == cthread) {
                const list_node *node = program->get_front(program)->nxt;
                while (node) {
                    const program_ctx *tmp = node->ptr;
                    if (hdr->pic_data.entry[i].pic_base == tmp->data) {
                        got = tmp;
                        break;
                    }

                    node = node->nxt;
                }
                break;
            }
        }
    }

    if (text && got && symbol->shndx != 0 && SYM_TYPE(symbol->info) == SYM_FUNC && SYM_BIND(symbol->info) == SYM_GLOBAL) {
        const char *str = sym_name_lookup(ctx, symbol, 1);
        if (str) {
            int ret = strcmp(str, sym);
            if (!ret) {
                ctx->ret = (void *) (text->data + symbol->value);
                return 1;
            }
        }
    }

    return 0;
}

static void *lib_sym_addr_lookup(const char *sym, cb_ctx *ctx) {
    if (sym && ctx) {
        ctx->ret = (void *)sym;
        foreach_symbol(find_sym_addr, ctx);


        return (ctx->ret != sym) ? ctx->ret : NULL;
    }

    return NULL;
}

static void *get_reloc_addr(list_ifc *program, uint32_t offset) {
    for (int i = 1; i <= 3; i++) {
        const program_ctx *p = program->get_idx(program, i);
        if (p && offset >= p->vaddr && offset < p->vaddr + (p->size - sizeof(program_ctx))) {
            return (void *)(p->data + (offset - p->vaddr));
        }
    }
    return NULL;
}

typedef struct dep_context_t {
    list_ifc *dep;
    int fd;
    elf_header *elf;
    list_ifc *section_cache;
} dep_context;

static int bind_relocations(list_ifc *program, cb_ctx *ctx) {
    const program_ctx *text = program->get_idx(program, LIST_TEXT_IDX);
    if (!text) {
        return 0;
    }

    dep_context deps[9];
    int dep_count = 0;

    const lib_header *self_hdr = program->get_idx(program, LIST_HDR_IDX);
    if (self_hdr) {
        deps[dep_count].dep = program;
        deps[dep_count].fd = ctx->fd;
        deps[dep_count].elf = ctx->elf;
        deps[dep_count].section_cache = ctx->cache;
        dep_count++;
    }

    for (unsigned i = 0; i < 8; i++) {
        list_ifc *dep = load_needed(ctx, i);
        if (!dep) {
            break;
        }

        const lib_header *dep_hdr = dep->get_idx(dep, LIST_HDR_IDX);
        if (dep_hdr) {
            int fd = -1;
            elf_header *elf = read_header(dep_hdr->name, &fd);
            if (elf) {
                list_ifc *section_cache = list_create(cell_alloc, cell_free);
                if (section_cache) {
                    deps[dep_count].dep = dep;
                    deps[dep_count].fd = fd;
                    deps[dep_count].elf = elf;
                    deps[dep_count].section_cache = section_cache;
                    dep_count++;
                } else {
                    cell_free(elf);
                    if (fd > 0) fclose(fd);
                }
            }
        }
    }

    unsigned reldyn_sz = 0;
    char *reldyn_buf = load_section(ctx, ".rel.dyn", &reldyn_sz);
    if (reldyn_buf) {
        for (rel_dyn_entry *entry = (void *) reldyn_buf;
            entry < (rel_dyn_entry *) &reldyn_buf[reldyn_sz]; ++entry) {

            unsigned type = entry->info & 0xff;
            void **reloc = get_reloc_addr(program, entry->offset);
            if (!reloc) {
                continue;
            }

            if (type == 0x17) { // R_ARM_RELATIVE
                uint32_t val = (uint32_t)*reloc;
                for (int i = 1; i <= 3; i++) {
                    const program_ctx *p = program->get_idx(program, i);
                    if (p && val >= p->vaddr && val < p->vaddr + (p->size - sizeof(program_ctx))) {
                        *reloc = (void *)(p->data + (val - p->vaddr));
                        break;
                    }
                }
            } else if (type == 0x15) { // R_ARM_GLOB_DAT
                unsigned sym_idx = entry->info >> 8;
                unsigned dynsym_sz = 0;
                symbol *dynsym_buf = load_section(ctx, ".dynsym", &dynsym_sz);
                if (dynsym_buf && sym_idx < (dynsym_sz / sizeof(symbol))) {
                    symbol *sym = &dynsym_buf[sym_idx];
                    const char *symname = sym_name_lookup(ctx, sym, 1);
                    if (symname) {
                        void *addr = NULL;
                        const char *src_name = self_hdr ? self_hdr->name : "unknown";
                        const char *dst_name = "unknown";
                        for (int d = 0; d < dep_count; d++) {
                            cb_ctx dep_ctx;
                            dep_ctx.elf   = deps[d].elf;
                            dep_ctx.fd    = deps[d].fd;
                            dep_ctx.param = deps[d].dep;
                            dep_ctx.ret   = (void *)symname;
                            dep_ctx.cache = deps[d].section_cache;

                            addr = lib_sym_addr_lookup(symname, &dep_ctx);
                            if (addr) {
                                const lib_header *dep_hdr = deps[d].dep->get_idx(deps[d].dep, LIST_HDR_IDX);
                                if (dep_hdr) {
                                    dst_name = dep_hdr->name;
                                }
                                break;
                            }
                        }
                        if (addr) {
                            *reloc = addr;
                            LOG_DBG("reloc: %s -> %p at %p (src: %s, dst: %s)", symname, addr, reloc, src_name, dst_name);
                        }
                    }
                }
            }
        }
    }

    if (dep_count > 0 && deps[0].dep == program) {
        deps[0].fd = -1;
        deps[0].elf = NULL;
        deps[0].section_cache = NULL;
    }

    for (int d = 0; d < dep_count; d++) {
        if (deps[d].section_cache) {
            free_section_cache(deps[d].section_cache);
        }
        if (deps[d].elf) {
            cell_free(deps[d].elf);
        }
        if (deps[d].fd > 0) {
            fclose(deps[d].fd);
        }
    }

    return 0;
}

static int setup_got(symbol *symbol, cb_ctx *ctx) {
    got_data *gdata = (void *) ctx->ret;
    list_ifc *program = (void *) ctx->param;
    const program_ctx *got  = program->get_idx(program, LIST_GOT_IDX);
    if (got && SYM_TYPE(symbol->info) == SYM_NONE && SYM_BIND(symbol->info) == SYM_GLOBAL) {
        const char *str = sym_name_lookup(ctx, symbol, 1);
        if (str) {
            if (!strcmp(str, LIB_GOT_START) || !strcmp(str, EXE_GOT_START)) {
                gdata->start = symbol->value;
            }
            if (!strcmp(str, LIB_GOT_END) || !strcmp(str, EXE_GOT_END)) {
                gdata->end = symbol->value;
            }
            const program_ctx *text = program->get_idx(program, LIST_TEXT_IDX);
            if (text && !strcmp(str, PIC_BASE)) {
                const lib_header *hdr  = program->get_idx(program, LIST_HDR_IDX);
                if (hdr) {
                    uint32_t *pic_data = (uint32_t *) (text->data + symbol->value);
                    *pic_data = (uint32_t) &hdr->pic_data;
                    LOG_DBG("PIC_DATA SET");
                }
            }
        }
    }

    return 0;
}

// POST-STAGE DEPENDENCY INTERATION LAYER: Flat loop processing to flatten stack
static void resolve_post_dependencies(list_ifc *program, cb_ctx *ctx) {
    (void) program;
    unsigned dynamic_sz = 0;
    dynamic_entry *dynamic = load_section(ctx, ".dynamic", &dynamic_sz);
    if (!dynamic) {
        return;
    }

    unsigned max_entries = dynamic_sz / sizeof(dynamic_entry);
    for (unsigned i = 0; i < max_entries; i++) {
        dynamic_entry *entry = &dynamic[i];
        if (entry->tag == 0) {
            break;
        }
        if (entry->tag == DT_NEEDED) {
            const char *symname = dynstr_lookup(ctx, entry->value);
            if (symname) {
                char fullpath[VFS_BUF_MAX];
                snprintf(fullpath, VFS_BUF_MAX, "%s%s", LIB_PATH, symname);
                elf_load_lib(fullpath);
            }
        }
    }
}

const void *elf_load_lib(const char *libname) {
    const void *ret = NULL;

    if (!libname) {
        return NULL;
    }

    list_ifc *program = lib_loaded(libname);
    list_ifc *section_cache = list_create(cell_alloc, cell_free);
    if (!section_cache) {
        goto cleanup;
    }
    if (program) {
        int loaded = 0;
        lib_header *hdr = (void *) program->get_idx(program, LIST_HDR_IDX);
        if (hdr) {
            const void *cthread = thread_get(NULL);
            for (int i = 0; i < hdr->pic_data.size; ++i) {
                if (hdr->pic_data.entry[i].pid == cthread) {
                    loaded = 1;
                    break;
                }
            }
            if (!loaded && hdr->pic_data.size < PIC_BASE_LIB_MAX) {
                const program_ctx *got_ctx  = program->get_idx(program, LIST_GOT_IDX);
                const program_ctx *data_ctx = program->get_idx(program, LIST_DATA_IDX);
                if (got_ctx && data_ctx) {
                    if (hdr->pic_data.size) {
                        program_ctx *got_copy  = cell_alloc(got_ctx->size);
                        if (!got_copy) {
                            return NULL;
                        }
                        program_ctx *data_copy = cell_alloc(data_ctx->size);
                        if (!data_copy) {
                            cell_free(got_copy);
                            return NULL;
                        }
                        memcpy(got_copy, got_ctx, got_ctx->size);
                        memcpy(data_copy, data_ctx, data_ctx->size);

                        program->insert_after(program, NULL, got_copy);
                        program->insert_after(program, NULL, data_copy);

                        for (uint32_t *got = (uint32_t *)(got_copy->data);
                            got < (uint32_t *)(got_copy->data + got_copy->size - sizeof(program_ctx)); ++got) {
                            if (*got >= (uint32_t)data_ctx->data &&
                                *got < (uint32_t)data_ctx->data + (data_ctx->size - sizeof(program_ctx))) {
                                *got -= (uint32_t) data_ctx->data;
                                *got += (uint32_t) data_copy->data;
                            }
                        }

                        hdr->pic_data.entry[hdr->pic_data.size].pid      = cthread;
                        hdr->pic_data.entry[hdr->pic_data.size].pic_base = got_copy->data;
                        hdr->pic_data.entry[hdr->pic_data.size].data_base = data_copy->data;
                        hdr->pic_data.size++;
                    } else {
                            for (uint32_t *got = (uint32_t *)(got_ctx->data);
                                got < (uint32_t *)(got_ctx->data + got_ctx->size - sizeof(program_ctx)); ++got) {
                                if (*got >= data_ctx->vaddr &&
                                    *got < data_ctx->vaddr + (data_ctx->size - sizeof(program_ctx))) {
                                    *got -= data_ctx->vaddr;
                                    *got += (uint32_t) data_ctx->data;
                                }
                            }

                            hdr->pic_data.size = 1;
                            hdr->pic_data.entry[0].pid      = cthread;
                            hdr->pic_data.entry[0].pic_base = got_ctx->data;
                            hdr->pic_data.entry[0].data_base = data_ctx->data;
                    }

                    loaded = 1;
                }
            }
        }

        if (section_cache) {
            free_section_cache(section_cache);
        }
        return loaded ? program : NULL;
    }
    lib_header *hdr = NULL;
    int fd = -1;
    CLEAN_MEM elf_header *elf = read_header(libname, &fd);
    if (!elf) {
        LOG_ERR("elf_load_lib: read_header failed for %s", libname);
    }
    if (elf) {
        program = list_create(cell_alloc, cell_free);
        if (!program) {
            goto cleanup;
        }

        hdr  = cell_alloc(sizeof(lib_header) + PIC_BASE_LIB_MAX * sizeof(pic_data_entry));
        if (!hdr) {
            goto cleanup;
        }

        hdr->name = strdup(libname);
        if (!hdr->name) {
            goto cleanup;
        }

        hdr->entry_offset = elf->entry_offset;

        memset(hdr->pic_data.entry, 0, PIC_BASE_LIB_MAX * sizeof(pic_data_entry));

        program->insert_after(program, NULL, hdr);

        got_data gdata = {
            .start      = 0,
            .end        = 0,
        };

        cb_ctx ctx = {
            .elf   = elf,
            .fd    = fd,
            .param = program,
            .ret   = &gdata,
            .cache = section_cache,
        };

        if (foreach_program(load_program, &ctx)) {
            goto cleanup;
        }

        if (foreach_symbol(setup_got, &ctx)) {
            goto cleanup;
        }

        const program_ctx *got_ctx  = program->get_idx(program, LIST_GOT_IDX);
        const program_ctx *data_ctx = program->get_idx(program, LIST_DATA_IDX);
        if (!got_ctx || !data_ctx) {
            goto cleanup;
        }

        gdata.end   -= gdata.start;
        gdata.start  = 0;

        if (gdata.end != got_ctx->size - sizeof(program_ctx)) {
            goto cleanup;
        }

        hdr->pic_data.size = 1;

        // R_ARM_RELATIVE relocations are handled in bind_relocations

        hdr->pic_data.entry[0].pid      = thread_get(NULL);
        hdr->pic_data.entry[0].pic_base = got_ctx->data;
        hdr->pic_data.entry[0].data_base = data_ctx->data;

        if (lib_register(program)) {
            goto cleanup;
        }

        resolve_post_dependencies(program, &ctx);

        if (bind_relocations(program, &ctx)) {
            goto cleanup;
        }

        // Close file to completely free descriptor memory before entering task processing loop
        if (fd > 0) {
            fclose(fd);
            fd = -1;
        }
        ret = program;
        const program_ctx *text_ctx  = program->get_idx(program, LIST_TEXT_IDX);
        LOG_DBG("  %s text_ctx (index %d): 0x%08x", libname, LIST_TEXT_IDX, (uint32_t)text_ctx);
        LOG_DBG("  %s got_ctx (index %d): 0x%08x", libname, LIST_GOT_IDX, (uint32_t)got_ctx);
        LOG_DBG("  %s data_ctx (index %d): 0x%08x", libname, LIST_DATA_IDX, (uint32_t)data_ctx);
    }

cleanup:

    if (section_cache) {
        free_section_cache(section_cache);
    }

    if (!ret) {
        if (program) {
            lib_header *h = (void *) program->get_idx(program, LIST_HDR_IDX);
            if (h && h->name) {
                cell_free(h->name);
            }
            program->destroy(program, cell_free);
        } else if (hdr) {
            if (hdr->name) {
                cell_free(hdr->name);
            }
            cell_free(hdr);
        }
    }

    if (fd > 0) {
        fclose(fd);
    }

    return ret;
}

const void *elf_load_exe(const char *exename) {
    const void *ret = NULL;

    if (!exename) {
        return NULL;
    }

    list_ifc *program = exe_loaded(exename);
    if (program) {
        int loaded = 0;
        const void *cthread = thread_get(NULL);

        lib_header *hdr = (void *) program->get_idx(program, LIST_HDR_IDX);
        if (hdr) {
            int found = 0;
            for (int i = 0; i < hdr->pic_data.size; i++) {
                if (hdr->pic_data.entry[i].pid == cthread) {
                    found = 1;
                    break;
                }
            }

            if (!found) {
                const program_ctx *got_ctx  = program->get_idx(program, LIST_GOT_IDX);
                const program_ctx *data_ctx = program->get_idx(program, LIST_DATA_IDX);
                if (got_ctx && data_ctx) {
                    if (hdr->pic_data.size > 0 && hdr->pic_data.size < PIC_BASE_LIB_MAX) {
                        program_ctx *got_copy  = cell_alloc(got_ctx->size);
                        if (!got_copy) {
                            return NULL;
                        }
                        program_ctx *data_copy = cell_alloc(data_ctx->size);
                        if (!data_copy) {
                            cell_free(got_copy);
                            return NULL;
                        }
                        memcpy(got_copy, got_ctx, got_ctx->size);
                        memcpy(data_copy, data_ctx, data_ctx->size);

                        program->insert_after(program, NULL, got_copy);
                        program->insert_after(program, NULL, data_copy);

                        for (uint32_t *got = (uint32_t *)(got_copy->data);
                            got < (uint32_t *)(got_copy->data + got_copy->size - sizeof(program_ctx)); ++got) {
                            if (*got >= (uint32_t)data_ctx->data &&
                                *got < (uint32_t)data_ctx->data + (data_ctx->size - sizeof(program_ctx))) {
                                *got -= (uint32_t) data_ctx->data;
                                *got += (uint32_t) data_copy->data;
                            }
                        }

                        hdr->pic_data.entry[hdr->pic_data.size].pid      = cthread;
                        hdr->pic_data.entry[hdr->pic_data.size].pic_base = got_copy->data;
                        hdr->pic_data.entry[hdr->pic_data.size].data_base = data_copy->data;
                        hdr->pic_data.size++;
                        loaded = 1;
                    } else if (hdr->pic_data.size == 0) {
                        // This shouldn't happen for exe, as size is initialized to 1
                        for (uint32_t *got = (uint32_t *)(got_ctx->data);
                            got < (uint32_t *)(got_ctx->data + got_ctx->size - sizeof(program_ctx)); ++got) {
                            if (*got >= data_ctx->vaddr &&
                                *got < data_ctx->vaddr + (data_ctx->size - sizeof(program_ctx))) {
                                *got -= data_ctx->vaddr;
                                *got += (uint32_t) data_ctx->data;
                            }
                        }

                        hdr->pic_data.size = 1;
                        hdr->pic_data.entry[0].pid      = cthread;
                        hdr->pic_data.entry[0].pic_base = got_ctx->data;
                        hdr->pic_data.entry[0].data_base = data_ctx->data;
                        loaded = 1;
                    }
                }
            } else {
                loaded = 1;
            }
        }

        if (loaded) {
            ret = program->get_idx(program, LIST_TEXT_IDX);
            if (ret) {
                return program;
            }
        }
        return NULL;
    }
    list_ifc *section_cache = list_create(cell_alloc, cell_free);
    if (!section_cache) {
        goto cleanup;
    }
    lib_header *hdr = NULL;
    int fd = -1;
    CLEAN_MEM elf_header *elf = read_header(exename, &fd);
    if (elf) {
        program = list_create(cell_alloc, cell_free);
        if (!program) {
            goto cleanup;
        }

        hdr = cell_alloc(sizeof(lib_header) + PIC_BASE_LIB_MAX * sizeof(pic_data_entry));
        if (!hdr) {
            goto cleanup;
        }

        hdr->name = strdup(exename);
        if (!hdr->name) {
            goto cleanup;
        }

        hdr->entry_offset = elf->entry_offset;

        memset(hdr->pic_data.entry, 0, PIC_BASE_LIB_MAX * sizeof(pic_data_entry));

        program->insert_after(program, NULL, hdr);

        got_data gdata = {
            .start      = 0,
            .end        = 0,
        };

        cb_ctx ctx = {
            .elf   = elf,
            .fd    = fd,
            .param = program,
            .ret   = &gdata,
            .cache = section_cache,
        };

        if (foreach_program(load_program, &ctx)) {
            LOG_ERR("elf_load_exe: foreach_program failed");
            goto cleanup;
        }


        if (foreach_symbol(setup_got, &ctx)) {
            LOG_ERR("elf_load_exe: foreach_symbol failed");
            goto cleanup;
        }


        const program_ctx *text_ctx = program->get_idx(program, LIST_TEXT_IDX);
        const program_ctx *got_ctx  = program->get_idx(program, LIST_GOT_IDX);
        const program_ctx *data_ctx = program->get_idx(program, LIST_DATA_IDX);

        LOG_DBG("Loaded program details:");
        LOG_DBG("  List size: %d", program->size(program));
        for (int i = 0; i < program->size(program); i++) {
            const void *ptr = program->get_idx(program, i);
            LOG_DBG("  Item %d pointer: 0x%08x", i, (uint32_t)ptr);
        }
        LOG_DBG("  text_ctx (index %d): 0x%08x", LIST_TEXT_IDX, (uint32_t)text_ctx);
        LOG_DBG("  got_ctx (index %d): 0x%08x", LIST_GOT_IDX, (uint32_t)got_ctx);
        LOG_DBG("  data_ctx (index %d): 0x%08x", LIST_DATA_IDX, (uint32_t)data_ctx);

        if (!text_ctx || !got_ctx || !data_ctx) {
            LOG_ERR("elf_load_exe: missing context (text:0x%08x, got=0x%08x, data=0x%08x)", (uint32_t)text_ctx, (uint32_t)got_ctx, (uint32_t)data_ctx);
            goto cleanup;
        }

        gdata.end   -= gdata.start;
        gdata.start  = 0;
        if (gdata.end != got_ctx->size - sizeof(program_ctx)) {
            LOG_ERR("elf_load_exe: got size mismatch (gdata.end=%d, got_size=%d)", gdata.end, got_ctx->size - sizeof(program_ctx));
            goto cleanup;
        }
        // R_ARM_RELATIVE relocations are handled in bind_relocations

        LOG_DBG("elf_load_exe: setting up pic_data");
        hdr->pic_data.size = 1;
        hdr->pic_data.entry[0].pid      = thread_get(NULL);
        hdr->pic_data.entry[0].pic_base = got_ctx->data;
        hdr->pic_data.entry[0].data_base = data_ctx->data;

        LOG_DBG("elf_load_exe: calling exe_register");
        if (exe_register(program)) {
            goto cleanup;
        }

        LOG_DBG("elf_load_exe: calling resolve_post_dependencies");
        resolve_post_dependencies(program, &ctx);

        LOG_DBG("elf_load_exe: calling bind_relocations");
        if (bind_relocations(program, &ctx)) {
            goto cleanup;
        }

        LOG_DBG("elf_load_exe: load complete");
        if (fd > 0) {
            fclose(fd);
            fd = -1;
        }
        ret = program;
    }

cleanup:

    if (section_cache) {
        free_section_cache(section_cache);
    }

    if (!ret) {
        if (program) {
            lib_header *h = (void *) program->get_idx(program, LIST_HDR_IDX);
            if (h && h->name) {
                cell_free(h->name);
            }
            program->destroy(program, cell_free);
        } else if (hdr) {
            if (hdr->name) {
                cell_free(hdr->name);
            }
            cell_free(hdr);
        }
    }

    if (fd > 0) {
        fclose(fd);
    }

    return ret;
}

elf_entry elf_get_entry(const void *elf) {
    if (elf) {
        list_ifc *program = (void *) elf;
        const lib_header *hdr = program->get_idx(program, LIST_HDR_IDX);
        const program_ctx *text_ctx = program->get_idx(program, LIST_TEXT_IDX);
        if (hdr && text_ctx) {
            return (void *) (((uint32_t)(text_ctx->data + hdr->entry_offset)) | 1);
        }
    }

    return NULL;
}

const void *elf_get_got(const void *elf) {
    if (elf) {
        list_ifc *program = (void *) elf;
        const program_ctx *got_ctx = program->get_idx(program, LIST_GOT_IDX);
        if (got_ctx) {
            return got_ctx->data;
        }
    }
    return NULL;
}

extern list_ifc *loaded_lib;
extern list_ifc *loaded_exe;

static void program_node_free(void *ptr) {
    if (ptr) {
        cell_free(ptr);
    }
}

static void unload_program_internal(list_ifc *program, list_ifc *loaded_list) {
    if (!program || !loaded_list) {
        return;
    }

    lib_header *hdr = (void *) program->get_idx(program, LIST_HDR_IDX);
    if (!hdr) {
        return;
    }

    // 1. Unload dependencies recursively
    int fd = fopen(hdr->name);
    if (fd > 0) {
        got_data gdata = {0};
        list_ifc *section_cache = list_create(cell_alloc, cell_free);
        if (section_cache) {
            cb_ctx ctx = {
                .elf = NULL,
                .fd = fd,
                .param = program,
                .ret = &gdata,
                .cache = section_cache,
            };

            unsigned dynamic_sz = 0;
            dynamic_entry *dynamic = load_section(&ctx, ".dynamic", &dynamic_sz);
            if (dynamic) {
                unsigned max_entries = dynamic_sz / sizeof(dynamic_entry);
                for (unsigned i = 0; i < max_entries; i++) {
                    dynamic_entry *entry = &dynamic[i];
                    if (entry->tag == 0) {
                        break;
                    }
                    if (entry->tag == DT_NEEDED) {
                        const char *symname = dynstr_lookup(&ctx, entry->value);
                        if (symname) {
                            char fullpath[VFS_BUF_MAX];
                            snprintf(fullpath, VFS_BUF_MAX, "%s%s", LIB_PATH, symname);
                            list_ifc *dep = lib_loaded(fullpath);
                            if (dep) {
                                elf_unload_lib(dep);
                            }
                        }
                    }
                }
            }
            free_section_cache(section_cache);
        }
        fclose(fd);
    }

    // 2. Remove from the global loaded list
    const list_node *node = loaded_list->get_front(loaded_list);
    while (node) {
        if (node->ptr == program) {
            loaded_list->delete(loaded_list, node, NULL);
            break;
        }
        node = node->nxt;
    }

    // 3. Free original structures
    if (hdr->name) {
        cell_free(hdr->name);
    }
    program->destroy(program, program_node_free);
}

int elf_unload_lib(const void *elf) {
    if (!elf) return -1;
    list_ifc *program = (list_ifc *)elf;
    lib_header *hdr = (void *) program->get_idx(program, LIST_HDR_IDX);
    if (!hdr) return -2;

    const void *cthread = thread_get(NULL);
    int thread_idx = -1;
    for (int i = 0; i < hdr->pic_data.size; ++i) {
        if (hdr->pic_data.entry[i].pid == cthread) {
            thread_idx = i;
            break;
        }
    }

    if (thread_idx != -1) {
        void *got_base = (void *)hdr->pic_data.entry[thread_idx].pic_base;
        void *data_base = (void *)hdr->pic_data.entry[thread_idx].data_base;

        const program_ctx *got_ctx  = program->get_idx(program, LIST_GOT_IDX);
        const program_ctx *data_ctx = program->get_idx(program, LIST_DATA_IDX);

        const list_node *node = program->get_front(program);
        while (node) {
            const list_node *next = node->nxt;
            program_ctx *pctx = node->ptr;
            if (got_base && got_ctx && got_base != got_ctx->data) {
                if (pctx->data == got_base) {
                    program->delete(program, node, program_node_free);
                }
            }
            if (data_base && data_ctx && data_base != data_ctx->data) {
                if (pctx->data == data_base) {
                    program->delete(program, node, program_node_free);
                }
            }
            node = next;
        }

        for (int i = thread_idx; i < hdr->pic_data.size - 1; ++i) {
            hdr->pic_data.entry[i] = hdr->pic_data.entry[i + 1];
        }
        hdr->pic_data.size--;
    }

    int used = 0;
    for (int i = 0; i < hdr->pic_data.size; ++i) {
        if (is_thread(hdr->pic_data.entry[i].pid)) {
            used = 1;
            break;
        }
    }

    if (!used) {
        unload_program_internal(program, loaded_lib);
    }

    return 0;
}

int elf_unload_exe(const void *elf) {
    if (!elf) return -1;
    list_ifc *program = (list_ifc *)elf;
    lib_header *hdr = (void *) program->get_idx(program, LIST_HDR_IDX);
    if (!hdr) return -2;

    const void *cthread = thread_get(NULL);
    int thread_idx = -1;
    for (int i = 0; i < hdr->pic_data.size; ++i) {
        if (hdr->pic_data.entry[i].pid == cthread) {
            thread_idx = i;
            break;
        }
    }

    if (thread_idx != -1) {
        void *got_base = (void *)hdr->pic_data.entry[thread_idx].pic_base;
        void *data_base = (void *)hdr->pic_data.entry[thread_idx].data_base;

        const program_ctx *got_ctx  = program->get_idx(program, LIST_GOT_IDX);
        const program_ctx *data_ctx = program->get_idx(program, LIST_DATA_IDX);

        const list_node *node = program->get_front(program);
        while (node) {
            const list_node *next = node->nxt;
            program_ctx *pctx = node->ptr;
            if (got_base && got_ctx && got_base != got_ctx->data) {
                if (pctx->data == got_base) {
                    program->delete(program, node, program_node_free);
                }
            }
            if (data_base && data_ctx && data_base != data_ctx->data) {
                if (pctx->data == data_base) {
                    program->delete(program, node, program_node_free);
                }
            }
            node = next;
        }

        for (int i = thread_idx; i < hdr->pic_data.size - 1; ++i) {
            hdr->pic_data.entry[i] = hdr->pic_data.entry[i + 1];
        }
        hdr->pic_data.size--;
    }

    int used = 0;
    for (int i = 0; i < hdr->pic_data.size; ++i) {
        if (is_thread(hdr->pic_data.entry[i].pid)) {
            used = 1;
            break;
        }
    }

    if (!used) {
        unload_program_internal(program, loaded_exe);
    }

    return 0;
}
