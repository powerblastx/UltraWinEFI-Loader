/*
 * UltraWinEFI Loader (UWELoader.efi) - www.powerblastx.com/software
 *
 * A UEFI boot loader that sits in front of the Windows Boot Manager and makes a
 * UEFI-only PC look the way legacy Windows (Vista / 7 / XP x64) expects, then
 * starts the boot manager unchanged. It never writes Windows files or the BCD.
 *
 * Install: bootmgfw.efi -> bootmgfw.bak (or bootx64.efi -> bootx64.bak), then
 * this file takes the original name. It starts "<its own name>.bak" from its
 * own folder (else bootmgfw.bak / bootx64.bak). Settings: UWE.ini in the same
 * folder. Log: UWE.log.
 *
 * Includes: settings, verbose output, log, MADT PC-AT fix, GOP window mode
 * (1024x768 by default, Resolution= in UWE.ini), INT 10h / VESA video layer,
 * chain-load.
 *
 * Written from the UEFI 2.x, ACPI 6.x and VESA VBE 3.0 specifications.
 * Freestanding C, no EDK2 / gnu-efi. Build:
 *   nasm -f bin -o int10.bin int10.asm   (int10.h holds the same bytes)
 *   clang -target x86_64-unknown-windows -ffreestanding -fshort-wchar -mno-red-zone
 *         -fno-stack-protector -fno-builtin -O2 -c uwe.c
 *   lld-link /subsystem:efi_application /entry:efi_main /nodefaultlib /out:UWELoader.efi uwe.o
 */
typedef unsigned char      UINT8;
typedef unsigned short     UINT16;
typedef unsigned int       UINT32;
typedef unsigned long long UINT64;
typedef long long          INT64;
typedef UINT64             UINTN;
typedef UINT64             EFI_STATUS;
typedef void              *EFI_HANDLE;
typedef void              *EFI_EVENT;
typedef unsigned short     CHAR16;

#define UWE_TITLE    L"UltraWinEFI Loader - Version 1.1 - www.powerblastx.com/software"
#define UWE_DESC     L"A UEFI Boot Loader for legacy Windows with MADT/PCAT and Int10h video patches"
/* found by the installer to tell this loader from Microsoft's boot manager */
__attribute__((used)) static const char uwe_marker[] = "UWE-LOADER-MARKER UltraWinEFI 1.1";

#define EFI_SUCCESS     0
#define EFIERR(x)       (0x8000000000000000ULL | (x))
#define EFI_NOT_READY   EFIERR(6)
#define EFI_NOT_FOUND   EFIERR(14)

typedef struct { UINT32 d1; UINT16 d2, d3; UINT8 d4[8]; } EFI_GUID;
typedef struct { UINT64 Signature; UINT32 Revision, HeaderSize, CRC32, Reserved; } EFI_TABLE_HEADER;

typedef struct { UINT16 ScanCode; CHAR16 UnicodeChar; } EFI_INPUT_KEY;
typedef struct SIMPLE_TEXT_INPUT {
    EFI_STATUS (*Reset)(struct SIMPLE_TEXT_INPUT *, UINT8);
    EFI_STATUS (*ReadKeyStroke)(struct SIMPLE_TEXT_INPUT *, EFI_INPUT_KEY *);
    EFI_EVENT WaitForKey;
} SIMPLE_TEXT_INPUT;

typedef struct SIMPLE_TEXT_OUTPUT {
    EFI_STATUS (*Reset)(struct SIMPLE_TEXT_OUTPUT *, UINT8);
    EFI_STATUS (*OutputString)(struct SIMPLE_TEXT_OUTPUT *, CHAR16 *);
    EFI_STATUS (*TestString)(struct SIMPLE_TEXT_OUTPUT *, CHAR16 *);
    EFI_STATUS (*QueryMode)(struct SIMPLE_TEXT_OUTPUT *, UINTN, UINTN *, UINTN *);
    EFI_STATUS (*SetMode)(struct SIMPLE_TEXT_OUTPUT *, UINTN);
    EFI_STATUS (*SetAttribute)(struct SIMPLE_TEXT_OUTPUT *, UINTN);
    EFI_STATUS (*ClearScreen)(struct SIMPLE_TEXT_OUTPUT *);
    EFI_STATUS (*SetCursorPosition)(struct SIMPLE_TEXT_OUTPUT *, UINTN, UINTN);
    EFI_STATUS (*EnableCursor)(struct SIMPLE_TEXT_OUTPUT *, UINT8);
    void *Mode;
} SIMPLE_TEXT_OUTPUT;

typedef struct { EFI_GUID VendorGuid; void *VendorTable; } EFI_CONFIGURATION_TABLE;
typedef struct { EFI_TABLE_HEADER Hdr; void *Fn[44]; } EFI_BOOT_SERVICES;
/* EFI_BOOT_SERVICES function order (UEFI spec 4.4) */
enum { BS_AllocatePages = 2, BS_AllocatePool = 5, BS_FreePool = 6, BS_WaitForEvent = 9, BS_HandleProtocol = 16,
       BS_LoadImage = 22, BS_StartImage = 23, BS_Stall = 28, BS_SetWatchdogTimer = 29,
       BS_LocateHandleBuffer = 36, BS_LocateProtocol = 37 };

typedef struct {
    EFI_TABLE_HEADER Hdr;
    CHAR16 *FirmwareVendor;
    UINT32 FirmwareRevision;
    EFI_HANDLE ConsoleInHandle;
    SIMPLE_TEXT_INPUT *ConIn;
    EFI_HANDLE ConsoleOutHandle;
    SIMPLE_TEXT_OUTPUT *ConOut;
    EFI_HANDLE StandardErrorHandle;
    void *StdErr;
    void *RuntimeServices;
    EFI_BOOT_SERVICES *BootServices;
    UINTN NumberOfTableEntries;
    EFI_CONFIGURATION_TABLE *ConfigurationTable;
} EFI_SYSTEM_TABLE;

typedef struct {
    UINT32 Revision;
    EFI_HANDLE ParentHandle;
    EFI_SYSTEM_TABLE *SystemTable;
    EFI_HANDLE DeviceHandle;
    void *FilePath;
    void *Reserved;
    UINT32 LoadOptionsSize;
    void *LoadOptions;
} EFI_LOADED_IMAGE;

typedef struct { UINT8 Type, SubType, Length[2]; } EFI_DEVICE_PATH;

typedef struct EFI_FILE {
    UINT64 Revision;
    EFI_STATUS (*Open)(struct EFI_FILE *, struct EFI_FILE **, CHAR16 *, UINT64, UINT64);
    EFI_STATUS (*Close)(struct EFI_FILE *);
    EFI_STATUS (*Delete)(struct EFI_FILE *);
    EFI_STATUS (*Read)(struct EFI_FILE *, UINTN *, void *);
    EFI_STATUS (*Write)(struct EFI_FILE *, UINTN *, void *);
    EFI_STATUS (*GetPosition)(struct EFI_FILE *, UINT64 *);
    EFI_STATUS (*SetPosition)(struct EFI_FILE *, UINT64);
    EFI_STATUS (*GetInfo)(struct EFI_FILE *, EFI_GUID *, UINTN *, void *);
    EFI_STATUS (*SetInfo)(struct EFI_FILE *, EFI_GUID *, UINTN, void *);
    EFI_STATUS (*Flush)(struct EFI_FILE *);
} EFI_FILE;
typedef struct EFI_SFS {
    UINT64 Revision;
    EFI_STATUS (*OpenVolume)(struct EFI_SFS *, EFI_FILE **);
} EFI_SFS;
#define FILE_READ   0x1ULL
#define FILE_WRITE  0x2ULL
#define FILE_CREATE 0x8000000000000000ULL

static const EFI_GUID ACPI20_GUID       = {0x8868e871, 0xe4f1, 0x11d3, {0xbc,0x22,0x00,0x80,0xc7,0x3c,0x88,0x81}};
static const EFI_GUID ACPI10_GUID       = {0xeb9d2d30, 0x2d88, 0x11d3, {0x9a,0x16,0x00,0x90,0x27,0x3f,0xc1,0x4d}};
static const EFI_GUID LOADED_IMAGE_GUID = {0x5b1b31a1, 0x9562, 0x11d2, {0x8e,0x3f,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static const EFI_GUID DEVICE_PATH_GUID  = {0x09576e91, 0x6d3f, 0x11d2, {0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static const EFI_GUID SFS_GUID          = {0x964e5b22, 0x6459, 0x11d2, {0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};

/* text colours (UEFI EFI_TEXT_ATTR, black background) */
enum { C_GREY = 0x07, C_BLUE = 0x09, C_GREEN = 0x0A, C_CYAN = 0x03,   /* EFI_CYAN: the light one (0x0B) looks almost white on some panels */ C_RED = 0x0C, C_YELLOW = 0x0E, C_WHITE = 0x0F };

static EFI_SYSTEM_TABLE *ST;
static EFI_BOOT_SERVICES *BS;
static EFI_HANDLE Image;
static EFI_FILE *Root;          /* the volume this loader was started from */

void *memset(void *d, int c, UINTN n) { UINT8 *p = d; while (n--) *p++ = (UINT8)c; return d; }
void *memcpy(void *d, const void *s, UINTN n) { UINT8 *p = d; const UINT8 *q = s; while (n--) *p++ = *q++; return d; }

static EFI_STATUS bs_handle(EFI_HANDLE h, const EFI_GUID *g, void **out)
{ return ((EFI_STATUS (*)(EFI_HANDLE, const EFI_GUID *, void **))BS->Fn[BS_HandleProtocol])(h, g, out); }
static void stall_us(UINTN us) { ((EFI_STATUS (*)(UINTN))BS->Fn[BS_Stall])(us); }
static void *pool(UINTN n)
{ void *p = 0; if (((EFI_STATUS (*)(UINT32, UINTN, void **))BS->Fn[BS_AllocatePool])(2, n, &p)) return 0; return p; }
static void pool_free(void *p) { if (p) ((EFI_STATUS (*)(void *))BS->Fn[BS_FreePool])(p); }

static int guid_eq(const EFI_GUID *a, const EFI_GUID *b)
{ const UINT8 *x = (const UINT8 *)a, *y = (const UINT8 *)b; for (int i = 0; i < 16; i++) if (x[i] != y[i]) return 0; return 1; }
static UINTN wlen(const CHAR16 *s) { UINTN n = 0; while (s[n]) n++; return n; }
static CHAR16 lower(CHAR16 c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static int wieq(const CHAR16 *a, const CHAR16 *b)
{ while (*a && *b) { if (lower(*a) != lower(*b)) return 0; a++; b++; } return *a == *b; }

/* ------------------------------------------------------------------ output
 * Lines are collected while the loader works (that part is instant) and then
 * shown with an even delay, so the whole log takes VerboseTime seconds.     */

#define MAXLINES 64
#define LINELEN  120
typedef struct { UINT8 tagColour; CHAR16 tag[12]; CHAR16 text[LINELEN]; UINT8 header; UINT8 logonly; } LINE;
static LINE Lines[MAXLINES];
static UINTN NLines;
static int Failed;              /* a [FAIL] line was added */

static CHAR16 *wcat(CHAR16 *d, UINTN cap, const CHAR16 *s)
{ UINTN n = wlen(d); while (*s && n + 1 < cap) d[n++] = *s++; d[n] = 0; return d; }
static CHAR16 *hcat(CHAR16 *d, UINTN cap, UINT64 v)
{
    CHAR16 b[20]; int n = 0, started = 0;
    b[n++] = '0'; b[n++] = 'x';
    for (int i = 60; i >= 0; i -= 4) {
        int x = (v >> i) & 15;
        if (x || started || i == 0) { started = 1; b[n++] = x < 10 ? '0' + x : 'A' + x - 10; }
    }
    b[n] = 0;
    return wcat(d, cap, b);
}
static CHAR16 *dcat(CHAR16 *d, UINTN cap, UINT64 v)
{
    CHAR16 b[24]; int n = 23; b[n] = 0;
    do { b[--n] = '0' + (CHAR16)(v % 10); v /= 10; } while (v);
    return wcat(d, cap, b + n);
}

static LINE *line(UINT8 colour, const CHAR16 *tag)
{
    LINE *l;
    if (NLines >= MAXLINES) return &Lines[MAXLINES - 1];
    l = &Lines[NLines++];
    memset(l, 0, sizeof(*l));
    l->tagColour = colour;
    if (tag) wcat(l->tag, 12, tag);
    if (colour == C_RED) Failed = 1;
    return l;
}
#define ACTION()   line(C_BLUE,  L"[action]")
#define HOOK()     line(C_BLUE,  L"[hook]")
#define SUCCESS()  line(C_GREEN, L"[SUCCESS]")
#define FAIL()     line(C_RED,   L"[FAIL]")
#define INFO()     line(C_GREY,  0)
static LINE *logonly(void) { LINE *l = line(C_GREY, 0); l->logonly = 1; wcat(l->text, LINELEN, L"          "); return l; }
static void blank(void) { line(C_GREY, 0); }

static void out(CHAR16 *s) { ST->ConOut->OutputString(ST->ConOut, s); }
static void colour(UINTN c) { ST->ConOut->SetAttribute(ST->ConOut, c); }

static void show_line(LINE *l)
{
    if (l->header) {
        colour(C_WHITE);
    } else if (l->tag[0]) {
        colour(l->tagColour); out(l->tag); colour(C_GREY);
        for (UINTN n = wlen(l->tag); n < 10; n++) out(L" ");
    } else {
        colour(C_GREY);
    }
    out(l->text);
    out(L"\r\n");
    colour(C_GREY);
}

/* ------------------------------------------------------------------ files */

static CHAR16 SelfPath[260];    /* \EFI\Microsoft\Boot\bootmgfw.efi */
static CHAR16 SelfDir[260];     /* \EFI\Microsoft\Boot\ */
static CHAR16 SelfName[64];     /* bootmgfw.efi */

static void get_self(void)
{
    EFI_LOADED_IMAGE *li = 0;
    UINTN n = 0, i;
    SelfPath[0] = 0;
    if (bs_handle(Image, &LOADED_IMAGE_GUID, (void **)&li) || !li || !li->FilePath) return;
    for (EFI_DEVICE_PATH *d = li->FilePath; !(d->Type == 0x7f && d->SubType == 0xff); ) {
        UINTN l = d->Length[0] | (d->Length[1] << 8);
        if (l < 4) break;
        if (d->Type == 4 && d->SubType == 4) {              /* file path node */
            CHAR16 *s = (CHAR16 *)((UINT8 *)d + 4);
            UINTN m = (l - 4) / 2;
            if (n && SelfPath[n - 1] != '\\' && m && s[0] != '\\' && n < 258) SelfPath[n++] = '\\';
            for (i = 0; i < m && s[i] && n < 258; i++) SelfPath[n++] = s[i] == '/' ? '\\' : s[i];
        }
        d = (EFI_DEVICE_PATH *)((UINT8 *)d + l);
    }
    SelfPath[n] = 0;
    memcpy(SelfDir, SelfPath, sizeof(SelfDir));
    while (n && SelfDir[n - 1] != '\\') n--;
    SelfDir[n] = 0;
    SelfName[0] = 0;
    wcat(SelfName, 64, SelfPath + n);
    if (!SelfDir[0]) { SelfDir[0] = '\\'; SelfDir[1] = 0; }
}

static void open_root(void)
{
    EFI_LOADED_IMAGE *li = 0;
    EFI_SFS *fs = 0;
    Root = 0;
    if (bs_handle(Image, &LOADED_IMAGE_GUID, (void **)&li) || !li) return;
    if (bs_handle(li->DeviceHandle, &SFS_GUID, (void **)&fs) || !fs) return;
    if (fs->OpenVolume(fs, &Root)) Root = 0;
}

static CHAR16 *in_dir(const CHAR16 *name)
{
    static CHAR16 b[300];
    b[0] = 0;
    wcat(b, 300, SelfDir);
    wcat(b, 300, name);
    return b;
}

static int file_exists(const CHAR16 *path)
{
    EFI_FILE *f = 0;
    if (!Root || Root->Open(Root, &f, (CHAR16 *)path, FILE_READ, 0)) return 0;
    f->Close(f);
    return 1;
}

/* reads a small file; returns a pool buffer with a 0 byte after the data */
static char *read_file(const CHAR16 *path, UINTN *len)
{
    EFI_FILE *f = 0;
    char *buf;
    UINTN n = 16384;
    *len = 0;
    if (!Root || Root->Open(Root, &f, (CHAR16 *)path, FILE_READ, 0)) return 0;
    buf = pool(n + 1);
    if (!buf) { f->Close(f); return 0; }
    if (f->Read(f, &n, buf)) n = 0;
    f->Close(f);
    buf[n] = 0;
    *len = n;
    return buf;
}

/* ------------------------------------------------------------------ settings */

static struct {
    int Verbose, VerboseTime, HeaderTime, LogFile, Madt, GopWindow, Int10, PassOptions, ChainAsSelf;
    UINT32 ResW, ResH;
    int GopAllOutputs, GopStrictBlt, Int10Low;
} Cfg = { 0, 4, 2, 1, 1, 1, 1, 1, 0, 1024, 768, 0, 0, 0 };
static int IniFound, IniBad;

static int key_is(const char *k, UINTN kl, const char *name)
{
    UINTN i;
    for (i = 0; i < kl && name[i]; i++) {
        char a = k[i], b = name[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return 0;
    }
    return i == kl && !name[i];
}

static void load_ini(void)
{
    UINTN len, i = 0;
    char *t = read_file(in_dir(L"UWE.ini"), &len);
    if (!t) return;
    IniFound = 1;
    if (len >= 3 && (UINT8)t[0] == 0xEF && (UINT8)t[1] == 0xBB && (UINT8)t[2] == 0xBF) i = 3;   /* UTF-8 BOM */
    while (i < len) {
        UINTN s = i, e, ks, ke, vs;
        while (i < len && t[i] != '\n') i++;
        e = i++;
        while (s < e && (t[s] == ' ' || t[s] == '\t')) s++;
        if (s >= e || t[s] == ';' || t[s] == '#' || t[s] == '[' || t[s] == '\r') continue;
        ks = s;
        while (s < e && t[s] != '=') s++;
        if (s >= e) { IniBad++; continue; }
        ke = s;
        while (ke > ks && (t[ke - 1] == ' ' || t[ke - 1] == '\t')) ke--;
        vs = s + 1;
        while (vs < e && (t[vs] == ' ' || t[vs] == '\t')) vs++;
        if (vs >= e || t[vs] < '0' || t[vs] > '9') { IniBad++; continue; }
        {
            int v = 0, v2 = -1;
            while (vs < e && t[vs] >= '0' && t[vs] <= '9' && v < 100000) v = v * 10 + (t[vs++] - '0');
            if (vs < e && (t[vs] == 'x' || t[vs] == 'X' || t[vs] == '*')) {        /* WxH */
                vs++; v2 = 0;
                while (vs < e && t[vs] >= '0' && t[vs] <= '9' && v2 < 100000) v2 = v2 * 10 + (t[vs++] - '0');
            }
            const char *k = t + ks;
            UINTN kl = ke - ks;
            if (key_is(k, kl, "Resolution")) {
                if (v >= 320 && v <= 8192 && v2 >= 200 && v2 <= 8192) { Cfg.ResW = (UINT32)v; Cfg.ResH = (UINT32)v2; }
                else IniBad++;
            }
            else if (key_is(k, kl, "Verbose"))     Cfg.Verbose = v > 3 ? 3 : v;
            else if (key_is(k, kl, "VerboseTime")) Cfg.VerboseTime = v > 30 ? 30 : v;
            else if (key_is(k, kl, "HeaderTime"))  Cfg.HeaderTime = v > 30 ? 30 : v;
            else if (key_is(k, kl, "LogFile"))     Cfg.LogFile = v != 0;
            else if (key_is(k, kl, "Madt"))        Cfg.Madt = v != 0;
            else if (key_is(k, kl, "GopWindow") || key_is(k, kl, "Gop1024")) Cfg.GopWindow = v > 2 ? 2 : v;
            else if (key_is(k, kl, "GopAllOutputs")) Cfg.GopAllOutputs = v != 0;
            else if (key_is(k, kl, "GopStrictBlt"))  Cfg.GopStrictBlt = v != 0;
            else if (key_is(k, kl, "Int10Low"))    Cfg.Int10Low = v != 0;
            else if (key_is(k, kl, "Int10"))       Cfg.Int10 = v != 0;
            else if (key_is(k, kl, "PassOptions")) Cfg.PassOptions = v != 0;
            else if (key_is(k, kl, "ChainAsSelf")) Cfg.ChainAsSelf = v != 0;
            else IniBad++;
        }
    }
    pool_free(t);
}

/* ------------------------------------------------------------------ MADT fix
 * ACPI MADT ("APIC") Flags bit 0 = PCAT_COMPAT. Windows 7's HAL stops with
 * 0x79 MISMATCHED_HAL when it is clear. Setting it and fixing the checksum
 * keeps the table valid for every later Windows version too.                */

static int sig_eq(const UINT8 *p, const char *s)
{ for (int i = 0; s[i]; i++) if (p[i] != (UINT8)s[i]) return 0; return 1; }
static UINT8 sum8(const UINT8 *p, UINT32 n) { UINT8 s = 0; while (n--) s += *p++; return s; }

static UINT64 MadtSeen[8];
static int MadtN, MadtFixed, MadtAlready, MadtFailed, Int10Ok;

static void fix_madt(UINT64 addr)
{
    UINT8 *t = (UINT8 *)(UINTN)addr;
    UINT32 len;
    LINE *l;
    for (int i = 0; i < MadtN; i++) if (MadtSeen[i] == addr) return;
    if (MadtN < 8) MadtSeen[MadtN++] = addr;
    len = *(UINT32 *)(t + 4);
    l = ACTION();
    wcat(l->text, LINELEN, L"ACPI: MADT at "); hcat(l->text, LINELEN, addr);
    wcat(l->text, LINELEN, L" (rev "); dcat(l->text, LINELEN, t[8]);
    wcat(l->text, LINELEN, L", "); dcat(l->text, LINELEN, len); wcat(l->text, LINELEN, L" bytes), flags ");
    hcat(l->text, LINELEN, *(UINT32 *)(t + 40));
    if (len < 44 || len > 0x10000) {
        wcat(FAIL()->text, LINELEN, L"MADT has a bad length - left alone");
        MadtFailed++;
        return;
    }
    if (t[40] & 1) { wcat(INFO()->text, LINELEN, L"          PC-AT compatible flag already set"); MadtAlready++; return; }
    t[40] |= 1;
    t[9] = 0;
    t[9] = (UINT8)(0 - sum8(t, len));
    if ((t[40] & 1) && sum8(t, len) == 0) {
        l = HOOK();
        wcat(l->text, LINELEN, L"MADT flags -> "); hcat(l->text, LINELEN, *(UINT32 *)(t + 40));
        wcat(l->text, LINELEN, L" (PC-AT compatible), checksum fixed");
        MadtFixed++;
    } else {
        wcat(FAIL()->text, LINELEN, L"MADT write did not stick (read-only table memory)");
        MadtFailed++;
    }
}

static void scan_sdt(UINT64 addr, int es)
{
    UINT8 *t = (UINT8 *)(UINTN)addr;
    UINT32 len, n;
    if (!t || !(sig_eq(t, "XSDT") || sig_eq(t, "RSDT"))) return;
    len = *(UINT32 *)(t + 4);
    if (len < 36 || len > 0x10000) return;
    n = (len - 36) / es;
    for (UINT32 i = 0; i < n; i++) {
        UINT64 e = es == 8 ? *(UINT64 *)(t + 36 + 8 * i) : *(UINT32 *)(t + 36 + 4 * i);
        if (e && sig_eq((UINT8 *)(UINTN)e, "APIC")) fix_madt(e);
    }
}

static void do_madt(void)
{
    blank();
    UINT8 *rsdp = 0;
    for (UINTN i = 0; i < ST->NumberOfTableEntries; i++)
        if (guid_eq(&ST->ConfigurationTable[i].VendorGuid, &ACPI20_GUID)) rsdp = ST->ConfigurationTable[i].VendorTable;
    if (!rsdp)
        for (UINTN i = 0; i < ST->NumberOfTableEntries; i++)
            if (guid_eq(&ST->ConfigurationTable[i].VendorGuid, &ACPI10_GUID)) rsdp = ST->ConfigurationTable[i].VendorTable;
    if (!rsdp || !sig_eq(rsdp, "RSD PTR ")) { wcat(FAIL()->text, LINELEN, L"ACPI: no RSDP found - MADT not patched"); return; }
    if (rsdp[15] >= 2 && *(UINT64 *)(rsdp + 24)) scan_sdt(*(UINT64 *)(rsdp + 24), 8);
    scan_sdt(*(UINT32 *)(rsdp + 16), 4);
    if (!MadtN) { wcat(FAIL()->text, LINELEN, L"ACPI: no MADT (APIC) table found"); return; }
    if (MadtFailed) return;
    wcat(SUCCESS()->text, LINELEN, MadtFixed ? L"MADT PC-AT patch applied" : L"MADT already PC-AT compatible - nothing to do");
}

/* ------------------------------------------------------------------ video
 * Two layers, both written from the UEFI and VESA VBE specifications:
 *
 * 1. GOP window (GopWindow): the first graphics output with a framebuffer
 *    gets one extra mode (1024x768 by default) shown as a window in the middle
 *    of the native screen. It is only listed: the firmware mode stays as it is
 *    until a Windows boot loader picks the extra mode itself (Windows Vista / 7
 *    boot manager and loader only use 1024x768 or 800x600 for graphics).
 * 2. INT 10h layer (Int10): a small video ROM at C000:0000 with a VESA BIOS
 *    (4F00-4F03) that describes the same framebuffer, plus the INT 10h vector.
 *    Windows Vista / 7 call INT 10h through the HAL's x86 emulator; without an
 *    answer they stop at "Starting Windows" or fall back to 640x480x4.        */

#include "int10.h"

typedef struct {
    UINT32 Version, HorizontalResolution, VerticalResolution, PixelFormat;
    UINT32 RedMask, GreenMask, BlueMask, ReservedMask;
    UINT32 PixelsPerScanLine;
} GOP_INFO;
typedef struct {
    UINT32 MaxMode, Mode;
    GOP_INFO *Info;
    UINTN SizeOfInfo;
    UINT64 FrameBufferBase;
    UINTN FrameBufferSize;
} GOP_MODE;
typedef struct GOP {
    EFI_STATUS (*QueryMode)(struct GOP *, UINT32, UINTN *, GOP_INFO **);
    EFI_STATUS (*SetMode)(struct GOP *, UINT32);
    EFI_STATUS (*Blt)(struct GOP *, void *, UINT32, UINTN, UINTN, UINTN, UINTN, UINTN, UINTN, UINTN);
    GOP_MODE *Mode;
} GOP;
static const EFI_GUID GOP_GUID = {0x9042a9de, 0x23dc, 0x4a38, {0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
#define EFI_UNSUPPORTED       EFIERR(3)
#define EFI_INVALID_PARAMETER EFIERR(2)

typedef struct {
    GOP *g;
    EFI_STATUS (*oQuery)(GOP *, UINT32, UINTN *, GOP_INFO **);
    EFI_STATUS (*oSet)(GOP *, UINT32);
    EFI_STATUS (*oBlt)(GOP *, void *, UINT32, UINTN, UINTN, UINTN, UINTN, UINTN, UINTN, UINTN);
    UINT32 native, extra;           /* firmware mode used under the window; the added mode */
    UINT32 ox, oy;                  /* window position on the native screen */
    int window;                     /* the window mode is set */
    int replaced;                   /* GopWindow=2: extra is a real mode the window stands in for */
    GOP_INFO winInfo;
    GOP_INFO *savedInfo;
    UINTN savedInfoSize, savedFbSize;
    UINT64 savedFb;
    UINT32 savedMode;
} GOPHOOK;
#define MAXGOP 4
static GOPHOOK Hooks[MAXGOP];
static int NHooks;

/* the framebuffer the INT 10h layer describes */
static struct {
    int ok;
    UINT64 fb;
    UINTN fbSize;
    UINT32 w, h, stride, format, rmask, gmask, bmask;
} Fb;

static GOPHOOK *hook_of(GOP *g)
{ for (int i = 0; i < NHooks; i++) if (Hooks[i].g == g) return &Hooks[i]; return 0; }

static void win_enter(GOPHOOK *h)
{
    GOP_MODE *m = h->g->Mode;
    UINT64 off = ((UINT64)h->oy * h->winInfo.PixelsPerScanLine + h->ox) * 4;
    h->savedInfo = m->Info; h->savedInfoSize = m->SizeOfInfo;
    h->savedFb = m->FrameBufferBase; h->savedFbSize = m->FrameBufferSize; h->savedMode = m->Mode;
    m->Mode = h->extra;
    m->Info = &h->winInfo;
    m->SizeOfInfo = sizeof(GOP_INFO);
    m->FrameBufferBase = h->savedFb + off;
    if (h->replaced)    /* exactly the window's pixels: last line ends at its right edge */
        m->FrameBufferSize = ((UINTN)(h->winInfo.VerticalResolution - 1) * h->winInfo.PixelsPerScanLine + h->winInfo.HorizontalResolution) * 4;
    else
        m->FrameBufferSize = h->savedFbSize > off ? h->savedFbSize - off : 0;
    h->window = 1;
}

static void win_leave(GOPHOOK *h)
{
    GOP_MODE *m = h->g->Mode;
    if (!h->window) return;
    m->Mode = h->savedMode;
    m->Info = h->savedInfo;
    m->SizeOfInfo = h->savedInfoSize;
    m->FrameBufferBase = h->savedFb;
    m->FrameBufferSize = h->savedFbSize;
    h->window = 0;
}

static EFI_STATUS h_query(GOP *g, UINT32 m, UINTN *size, GOP_INFO **info)
{
    GOPHOOK *h = hook_of(g);
    if (!h) return EFI_UNSUPPORTED;
    if (m != h->extra) return h->oQuery(g, m, size, info);
    if (!size || !info) return EFI_INVALID_PARAMETER;
    *info = pool(sizeof(GOP_INFO));        /* the caller frees it */
    if (!*info) return EFIERR(9);
    memcpy(*info, &h->winInfo, sizeof(GOP_INFO));
    *size = sizeof(GOP_INFO);
    return EFI_SUCCESS;
}

static EFI_STATUS h_set(GOP *g, UINT32 m)
{
    GOPHOOK *h = hook_of(g);
    GOP_INFO *ni;
    UINT32 black = 0;
    EFI_STATUS st;
    if (!h) return EFI_UNSUPPORTED;
    win_leave(h);
    if (m != h->extra) return h->oSet(g, m);
    /* GopWindow=2 keeps the hardware in the native mode: only switch if it left it */
    if (!h->replaced || g->Mode->Mode != h->native)
        if ((st = h->oSet(g, h->native))) return st;
    ni = g->Mode->Info;
    if (ni) h->oBlt(g, &black, 0, 0, 0, 0, 0, ni->HorizontalResolution, ni->VerticalResolution, 0);   /* black borders */
    win_enter(h);
    return EFI_SUCCESS;
}

/* in the window, screen-side coordinates are moved by the window's position.
 * Drawing that reaches past the window is passed on (the firmware clips it), so
 * the firmware's own text console, which still thinks in full-screen sizes,
 * keeps drawing. GopStrictBlt=1 rejects it instead (the old beta behaviour). */
static EFI_STATUS h_blt(GOP *g, void *buf, UINT32 op, UINTN sx, UINTN sy, UINTN dx, UINTN dy,
                        UINTN w, UINTN hgt, UINTN delta)
{
    GOPHOOK *h = hook_of(g);
    if (!h) return EFI_UNSUPPORTED;
    if (h->window && op <= 3) {
        UINT32 W = h->winInfo.HorizontalResolution, H = h->winInfo.VerticalResolution;
        if (op == 1 || op == 3) {                       /* VideoToBltBuffer, VideoToVideo: source on screen */
            if (Cfg.GopStrictBlt && (sx + w > W || sy + hgt > H)) return EFI_INVALID_PARAMETER;
            sx += h->ox; sy += h->oy;
        }
        if (op == 0 || op == 2 || op == 3) {            /* VideoFill, BufferToVideo, VideoToVideo: target on screen */
            if (Cfg.GopStrictBlt && (dx + w > W || dy + hgt > H)) return EFI_INVALID_PARAMETER;
            dx += h->ox; dy += h->oy;
        }
        if ((op == 1 || op == 2) && !delta) delta = w * 4;    /* keep the caller's buffer stride */
    }
    return h->oBlt(g, buf, op, sx, sy, dx, dy, w, hgt, delta);
}

/* adds the window mode to one graphics output; returns 1 if added */
static int hook_gop(GOP *g, UINTN index)
{
    GOP_INFO *ni = g->Mode->Info;
    GOPHOOK *h;
    LINE *l;
    UINT32 W = Cfg.ResW, H = Cfg.ResH, real = 0xFFFFFFFFu;
    for (UINT32 i = 0; i < g->Mode->MaxMode; i++) {
        UINTN sz; GOP_INFO *q = 0;
        if (!g->QueryMode(g, i, &sz, &q) && q) {
            int hit = q->HorizontalResolution == W && q->VerticalResolution == H;
            pool_free(q);
            if (hit && Cfg.GopWindow == 2) {    /* the first real mode of that size gets replaced */
                if (i == g->Mode->Mode) {
                    l = INFO(); wcat(l->text, LINELEN, L"          output "); dcat(l->text, LINELEN, index);
                    wcat(l->text, LINELEN, L" is already in "); dcat(l->text, LINELEN, W); wcat(l->text, LINELEN, L"x");
                    dcat(l->text, LINELEN, H); wcat(l->text, LINELEN, L" - no window needed");
                    return 0;
                }
                real = i;
                break;
            }
            if (hit) {
                l = INFO(); wcat(l->text, LINELEN, L"          output "); dcat(l->text, LINELEN, index);
                wcat(l->text, LINELEN, L" already has a real "); dcat(l->text, LINELEN, W); wcat(l->text, LINELEN, L"x");
                dcat(l->text, LINELEN, H); wcat(l->text, LINELEN, L" mode ("); dcat(l->text, LINELEN, i);
                wcat(l->text, LINELEN, L") - no window needed");
                return 0;
            }
        }
    }
    if (ni->HorizontalResolution < W || ni->VerticalResolution < H) {
        l = INFO(); wcat(l->text, LINELEN, L"          output "); dcat(l->text, LINELEN, index);
        wcat(l->text, LINELEN, L" is smaller than "); dcat(l->text, LINELEN, W); wcat(l->text, LINELEN, L"x");
        dcat(l->text, LINELEN, H); wcat(l->text, LINELEN, L" - no window added");
        return 0;
    }
    if (NHooks >= MAXGOP) return 0;
    h = &Hooks[NHooks++];
    memset(h, 0, sizeof(*h));
    h->g = g;
    h->oQuery = g->QueryMode; h->oSet = g->SetMode; h->oBlt = g->Blt;
    h->native = g->Mode->Mode;
    h->extra = real != 0xFFFFFFFFu ? real : g->Mode->MaxMode;
    h->replaced = real != 0xFFFFFFFFu;
    h->ox = (ni->HorizontalResolution - W) / 2;
    h->oy = (ni->VerticalResolution - H) / 2;
    memcpy(&h->winInfo, ni, sizeof(GOP_INFO));          /* same pixel format and line length */
    h->winInfo.HorizontalResolution = W;
    h->winInfo.VerticalResolution = H;
    g->QueryMode = h_query; g->SetMode = h_set; g->Blt = h_blt;
    if (h->replaced) {
        l = HOOK();
        wcat(l->text, LINELEN, L"output "); dcat(l->text, LINELEN, index);
        wcat(l->text, LINELEN, L": real "); dcat(l->text, LINELEN, W); wcat(l->text, LINELEN, L"x"); dcat(l->text, LINELEN, H);
        wcat(l->text, LINELEN, L" mode "); dcat(l->text, LINELEN, h->extra);
        wcat(l->text, LINELEN, L" replaced by a window (GopWindow=2)");
        l = logonly(); wcat(l->text, LINELEN, L"  window at "); dcat(l->text, LINELEN, h->ox);
        wcat(l->text, LINELEN, L","); dcat(l->text, LINELEN, h->oy);
        wcat(l->text, LINELEN, L" on native mode "); dcat(l->text, LINELEN, h->native);
        wcat(l->text, LINELEN, L", stride "); dcat(l->text, LINELEN, h->winInfo.PixelsPerScanLine);
        wcat(l->text, LINELEN, L" - the hardware stays in the native mode");
        return 1;
    }
    g->Mode->MaxMode = h->extra + 1;
    l = HOOK();
    wcat(l->text, LINELEN, L"GOP mode "); dcat(l->text, LINELEN, h->extra);
    wcat(l->text, LINELEN, L" added: "); dcat(l->text, LINELEN, W); wcat(l->text, LINELEN, L"x"); dcat(l->text, LINELEN, H);
    wcat(l->text, LINELEN, L" window at "); dcat(l->text, LINELEN, h->ox);
    wcat(l->text, LINELEN, L","); dcat(l->text, LINELEN, h->oy);
    l = logonly(); wcat(l->text, LINELEN, L"  on output "); dcat(l->text, LINELEN, index);
    wcat(l->text, LINELEN, L" - listed only, not switched to");
    return 1;
}

static void do_gop(void)
{
    EFI_STATUS (*LocateHandleBuffer)(UINT32, const EFI_GUID *, void *, UINTN *, EFI_HANDLE **) = BS->Fn[BS_LocateHandleBuffer];
    EFI_HANDLE *hs = 0;
    UINTN n = 0;
    LINE *l;
    int added = 0, tried = 0;

    blank();
    if (LocateHandleBuffer(2, &GOP_GUID, 0, &n, &hs) || !n) {
        wcat(FAIL()->text, LINELEN, L"GOP: no graphics output found");
        return;
    }
    l = ACTION(); wcat(l->text, LINELEN, L"GOP: "); dcat(l->text, LINELEN, n);
    wcat(l->text, LINELEN, n == 1 ? L" graphics output" : L" graphics outputs");
    for (UINTN i = 0; i < n; i++) {
        GOP *g = 0;
        GOP_INFO *ni;
        if (bs_handle(hs[i], &GOP_GUID, (void **)&g) || !g || !g->Mode || !(ni = g->Mode->Info)) continue;
        l = INFO();
        wcat(l->text, LINELEN, L"          output "); dcat(l->text, LINELEN, i);
        wcat(l->text, LINELEN, L": "); dcat(l->text, LINELEN, ni->HorizontalResolution);
        wcat(l->text, LINELEN, L"x"); dcat(l->text, LINELEN, ni->VerticalResolution);
        wcat(l->text, LINELEN, L", stride "); dcat(l->text, LINELEN, ni->PixelsPerScanLine);
        wcat(l->text, LINELEN, L", fb "); hcat(l->text, LINELEN, g->Mode->FrameBufferBase);
        l = logonly();
        wcat(l->text, LINELEN, L"  mode "); dcat(l->text, LINELEN, g->Mode->Mode);
        wcat(l->text, LINELEN, L" of "); dcat(l->text, LINELEN, g->Mode->MaxMode);
        wcat(l->text, LINELEN, L", pixel format "); dcat(l->text, LINELEN, ni->PixelFormat);
        wcat(l->text, LINELEN, L", fb size "); hcat(l->text, LINELEN, g->Mode->FrameBufferSize);

        if (!Fb.ok && ni->PixelFormat <= 2 && g->Mode->FrameBufferBase) {
            Fb.ok = 1;
            Fb.fb = g->Mode->FrameBufferBase; Fb.fbSize = g->Mode->FrameBufferSize;
            Fb.w = ni->HorizontalResolution; Fb.h = ni->VerticalResolution;
            Fb.stride = ni->PixelsPerScanLine; Fb.format = ni->PixelFormat;
            Fb.rmask = ni->RedMask; Fb.gmask = ni->GreenMask; Fb.bmask = ni->BlueMask;
        }
        if (!Cfg.GopWindow || hook_of(g)) continue;
        if (ni->PixelFormat > 2 || !g->Mode->FrameBufferBase) {
            wcat(INFO()->text, LINELEN, L"          no framebuffer (Blt only) - no window added");
            continue;
        }
        /* like Gop1024: only the first usable output (the one Windows draws on),
           unless GopAllOutputs=1 */
        if (tried && !Cfg.GopAllOutputs) continue;
        tried = 1;
        added += hook_gop(g, i);
    }
    pool_free(hs);
    if (!Cfg.GopWindow) wcat(INFO()->text, LINELEN, L"GOP window off (GopWindow=0)");
    else if (added) {
        l = SUCCESS(); dcat(l->text, LINELEN, Cfg.ResW); wcat(l->text, LINELEN, L"x"); dcat(l->text, LINELEN, Cfg.ResH);
        wcat(l->text, LINELEN, L" GOP window mode ready");
    }
}

/* --- INT 10h layer ---------------------------------------------------- */

#define ROM_BASE   0xC0000
#define ROM_SIZE   0x1000
#define R_CURMODE  0x0040
#define R_MODELIST 0x0044
#define R_STRINGS  0x0060
#define R_VBEINFO  0x0100
#define R_MODEINFO 0x0300
#define R_CODE     0x0700
#define MAXVBE     4

/* Int10Low=1 (XP x64 / Server 2003 x64): everything in 02D0-03FF and 0500-07FF,
 * the only real-mode memory NT 5.2's HAL emulator can reach. Must match int10low.asm. */
#define L_CURMODE  0x02D0
#define L_MODELIST 0x02D2
#define L_VBEHDR   0x02D8
#define L_MODEINFO 0x0300
#define L_MI_LEN   0x42
#define L_STRINGS  0x0384
#define L_STR_END  0x0400
#define L_CODE     0x0500
#define L_CODE_END 0x0800

static volatile UINTN LowBase;            /* 0, read at run time (address 0 is the real-mode IVT) */
static volatile UINTN RomBase = ROM_BASE;

#ifdef UWE_HOSTTEST
static UINT32 pci_rd(UINT32 dev, UINT32 fn, UINT32 reg) { return dev == 2 ? (reg == 0 ? 0x31858086u : 0x03000006u) : 0xFFFFFFFFu; }
#else
static inline void outl(UINT16 p, UINT32 v) { __asm__ volatile("outl %0, %1" :: "a"(v), "Nd"(p)); }
static inline UINT32 inl(UINT16 p) { UINT32 v; __asm__ volatile("inl %1, %0" : "=a"(v) : "Nd"(p)); return v; }
static UINT32 pci_rd(UINT32 dev, UINT32 fn, UINT32 reg)
{ outl(0xCF8, 0x80000000u | (dev << 11) | (fn << 8) | (reg & 0xFC)); return inl(0xCFC); }
#endif

static void put16(UINT8 *p, UINT16 v) { p[0] = (UINT8)v; p[1] = (UINT8)(v >> 8); }
static void put32(UINT8 *p, UINT32 v) { put16(p, (UINT16)v); put16(p + 2, (UINT16)(v >> 16)); }

static UINT8 mask_pos(UINT32 m) { UINT8 p = 0; if (!m) return 0; while (!(m & 1)) { m >>= 1; p++; } return p; }
static UINT8 mask_size(UINT32 m) { UINT8 s = 0; while (m) { s += m & 1; m >>= 1; } return s; }

static void mode_info(UINT8 *mi, UINT32 w, UINT32 h, UINT32 pitch, UINT32 base)
{
    UINT8 rp, rs, gp, gs, bp, bs, xp, xs;
    if (Fb.format == 0)      { rp = 0;  gp = 8; bp = 16; rs = gs = bs = 8; }     /* R,G,B,x in memory */
    else if (Fb.format == 1) { rp = 16; gp = 8; bp = 0;  rs = gs = bs = 8; }     /* B,G,R,x in memory */
    else { rp = mask_pos(Fb.rmask); rs = mask_size(Fb.rmask); gp = mask_pos(Fb.gmask); gs = mask_size(Fb.gmask);
           bp = mask_pos(Fb.bmask); bs = mask_size(Fb.bmask); }
    xp = 24; xs = 8;
    memset(mi, 0, 256);
    put16(mi + 0, 0x00FB);      /* supported, extra info, BIOS output, colour, graphics, not VGA, no window, LFB */
    put16(mi + 16, (UINT16)pitch);
    put16(mi + 18, (UINT16)w);
    put16(mi + 20, (UINT16)h);
    mi[22] = 8; mi[23] = 16;    /* character cell */
    mi[24] = 1;                 /* planes */
    mi[25] = 32;                /* bits per pixel */
    mi[26] = 1;                 /* banks */
    mi[27] = 6;                 /* direct colour */
    mi[29] = 0;                 /* image pages - 1 */
    mi[30] = 1;
    mi[31] = rs; mi[32] = rp; mi[33] = gs; mi[34] = gp; mi[35] = bs; mi[36] = bp; mi[37] = xs; mi[38] = xp;
    put32(mi + 40, base);
    put16(mi + 50, (UINT16)pitch);   /* linear modes */
    mi[53] = 0;
    mi[54] = rs; mi[55] = rp; mi[56] = gs; mi[57] = gp; mi[58] = bs; mi[59] = bp; mi[60] = xs; mi[61] = xp;
}

static UINT16 put_str(UINT8 *rom, UINT16 *at, const char *s)
{
    UINT16 o = *at;
    while (*s && *at < R_VBEINFO - 1) rom[(*at)++] = (UINT8)*s++;
    rom[(*at)++] = 0;
    return o;
}

/* Int10Low: copy the handler and a compact copy of the ROM's data (img) to
 * 02D0-03FF / 0500-07FF, with every far pointer as 0000:xxxx. 1 = ok. */
static int int10_low(const UINT8 *img, UINT32 nm)
{
    static UINT8 lo[L_CODE_END];
    volatile UINT8 *low = (volatile UINT8 *)LowBase;
    const UINT8 *vi = img + R_VBEINFO;
    UINT16 sp = L_STRINGS, p[4];
    UINT32 i;

    if (nm > 2 || sizeof(int10_low_code) > L_CODE_END - L_CODE) { wcat(FAIL()->text, LINELEN, L"INT 10h: low-memory layout is full"); return 0; }
    memset(lo, 0, sizeof(lo));
    put16(lo + L_CURMODE, 0x0003);
    for (i = 0; i < nm; i++) put16(lo + L_MODELIST + 2 * i, (UINT16)(img[R_MODELIST + 2 * i] | img[R_MODELIST + 2 * i + 1] << 8));
    put16(lo + L_MODELIST + 2 * nm, 0xFFFF);
    /* strings: the ROM's OEM, vendor, product and revision strings, in order */
    for (i = 0; i < 4; i++) {
        UINT16 src = (UINT16)(vi[6 + (i == 0 ? 0 : 12 + 4 * i)] | vi[7 + (i == 0 ? 0 : 12 + 4 * i)] << 8);
        p[i] = sp;
        while (img[src] && sp < L_STR_END - 1) lo[sp++] = img[src++];
        lo[sp++] = 0;
    }
    memcpy(lo + L_VBEHDR, vi, 34);
    put32(lo + L_VBEHDR + 6, p[0]);
    put32(lo + L_VBEHDR + 14, L_MODELIST);
    put32(lo + L_VBEHDR + 22, p[1]);
    put32(lo + L_VBEHDR + 26, p[2]);
    put32(lo + L_VBEHDR + 30, p[3]);
    for (i = 0; i < nm; i++) memcpy(lo + L_MODEINFO + L_MI_LEN * i, img + R_MODEINFO + 256 * i, L_MI_LEN);
    memcpy(lo + L_CODE, int10_low_code, sizeof(int10_low_code));

    for (i = 0x2D0; i < 0x400; i++) low[i] = lo[i];
    for (i = L_CODE; i < L_CODE_END; i++) low[i] = lo[i];
    for (i = 0x2D0; i < L_CODE_END; i++) {
        if (i == 0x400) i = L_CODE;
        if (low[i] != lo[i]) { wcat(FAIL()->text, LINELEN, L"INT 10h: low memory 02D0-07FF is not writable"); return 0; }
    }
    wcat(logonly()->text, LINELEN, L"  Int10Low: handler at 0500, data at 02D0-03FF (XP x64 / Server 2003 x64 layout)");
    return 1;
}

static void do_int10(void)
{
    EFI_STATUS (*AllocatePages)(UINT32, UINT32, UINTN, UINT64 *) = BS->Fn[BS_AllocatePages];
    volatile UINT8 *rom = (volatile UINT8 *)RomBase;
    static UINT8 img[ROM_SIZE];
    UINT64 a;
    UINT16 vid = 0x8086, did = 0, sp = R_STRINGS, modes[MAXVBE];
    UINT32 pitch, nm = 0, i;
    int romok = 1;
    LINE *l;

    blank();
    if (!Cfg.Int10) { wcat(INFO()->text, LINELEN, L"INT 10h video layer off (Int10=0)"); return; }
    if (!Fb.ok) { wcat(FAIL()->text, LINELEN, L"INT 10h: no linear framebuffer to describe"); return; }
    if (Fb.fb + Fb.fbSize > 0x100000000ULL) { wcat(FAIL()->text, LINELEN, L"INT 10h: framebuffer is above 4 GB - VESA can't reach it"); return; }
    pitch = Fb.stride * 4;

    /* keep the ROM area out of Windows' free memory; may already be reserved */
    a = ROM_BASE;
    l = ACTION(); wcat(l->text, LINELEN, L"INT 10h: video ROM area C0000-C7FFF");
    l = logonly(); wcat(l->text, LINELEN, AllocatePages(2, 0, 8, &a) ? L"  already reserved by firmware" : L"  reserved");
    a = 0;
    AllocatePages(2, 0, 1, &a);            /* page 0 (IVT/BDA); fine if it is already taken */

    /* the area must be writable RAM */
    rom[ROM_SIZE - 1] = 0x5A;
    if (rom[ROM_SIZE - 1] != 0x5A) {
        static const EFI_GUID LR2 = {0x70101eaf, 0x0085, 0x440c, {0xb3,0x56,0x8e,0xe3,0x6f,0xef,0x24,0xf0}};
        struct { void *Decode, *Lock, *BootLock; EFI_STATUS (*UnLock)(void *, UINT32, UINT32, UINT32 *); } *lr = 0;
        EFI_STATUS (*LocateProtocol)(const EFI_GUID *, void *, void **) = BS->Fn[BS_LocateProtocol];
        UINT32 gran = 0;
        if (!LocateProtocol(&LR2, 0, (void **)&lr) && lr) {
            lr->UnLock(lr, ROM_BASE, 0x8000, &gran);
            wcat(logonly()->text, LINELEN, L"  legacy region was locked - unlocked");
        }
        rom[ROM_SIZE - 1] = 0x5A;
        if (rom[ROM_SIZE - 1] != 0x5A) {
            if (!Cfg.Int10Low) { wcat(FAIL()->text, LINELEN, L"INT 10h: C0000 is not writable - video layer not installed"); return; }
            wcat(logonly()->text, LINELEN, L"  C0000 is not writable - no ROM copy there (Int10Low does not need it)");
            romok = 0;
        }
    }

    /* display controller on PCI bus 0, for the ROM's PCI header */
    for (UINT32 d = 0; d < 32; d++) {
        UINT32 id = pci_rd(d, 0, 0), cc;
        if ((id & 0xFFFF) == 0xFFFF) continue;
        cc = pci_rd(d, 0, 8);
        if ((cc >> 24) == 0x03) { vid = (UINT16)id; did = (UINT16)(id >> 16); break; }
    }

    /* modes: the 1024x768 window first, then the full screen */
    if (Fb.w >= Cfg.ResW && Fb.h >= Cfg.ResH) modes[nm++] = 0x140;
    if (Fb.w != Cfg.ResW || Fb.h != Cfg.ResH) modes[nm++] = 0x141;

    memset(img, 0, sizeof(img));
    img[0] = 0x55; img[1] = 0xAA; img[2] = ROM_SIZE / 512;
    img[3] = 0xCB;                                  /* init entry: retf */
    img[8] = 0xCF;                                  /* iret */
    put16(img + 0x18, 0x20);
    memcpy(img + 0x20, "PCIR", 4);
    put16(img + 0x24, vid); put16(img + 0x26, did);
    put16(img + 0x2A, 0x18);
    img[0x2D] = 0x00; img[0x2E] = 0x00; img[0x2F] = 0x03;          /* class 03 00 00: VGA display */
    put16(img + 0x30, ROM_SIZE / 512);
    put16(img + 0x32, 1);
    img[0x34] = 0; img[0x35] = 0x80;                                /* x86 code, last image */
    put16(img + R_CURMODE, 0x0003);
    for (i = 0; i < nm; i++) put16(img + R_MODELIST + 2 * i, modes[i]);
    put16(img + R_MODELIST + 2 * nm, 0xFFFF);

    {
        UINT8 *vi = img + R_VBEINFO;
        UINT16 oem = put_str(img, &sp, "UltraWinEFI VESA BIOS"), ven = put_str(img, &sp, "PBX Software"),
               prod = put_str(img, &sp, "UltraWinEFI Video"), rev = put_str(img, &sp, "1.1");
        UINT32 mem = (UINT32)((Fb.fbSize + 0xFFFF) >> 16);
        if (mem < (pitch * Fb.h + 0xFFFF) >> 16) mem = (pitch * Fb.h + 0xFFFF) >> 16;
        memcpy(vi, "VESA", 4);
        put16(vi + 4, 0x0300);
        put32(vi + 6, 0xC0000000u | oem);
        put32(vi + 10, 0);
        put32(vi + 14, 0xC0000000u | R_MODELIST);
        put16(vi + 18, (UINT16)(mem > 0xFFFF ? 0xFFFF : mem));
        put16(vi + 20, 0x0100);
        put32(vi + 22, 0xC0000000u | ven);
        put32(vi + 26, 0xC0000000u | prod);
        put32(vi + 30, 0xC0000000u | rev);
    }
    for (i = 0; i < nm; i++) {
        if (modes[i] == 0x140) {
            UINT32 ox = (Fb.w - Cfg.ResW) / 2, oy = (Fb.h - Cfg.ResH) / 2;
            mode_info(img + R_MODEINFO + 256 * i, Cfg.ResW, Cfg.ResH, pitch, (UINT32)(Fb.fb + ((UINT64)oy * Fb.stride + ox) * 4));
        } else {
            mode_info(img + R_MODEINFO + 256 * i, Fb.w, Fb.h, pitch, (UINT32)Fb.fb);
        }
    }
    memcpy(img + R_CODE, int10_code, sizeof(int10_code));
    img[ROM_SIZE - 1] = (UINT8)(0 - sum8(img, ROM_SIZE - 1));

    if (romok) {
        for (i = 0; i < ROM_SIZE; i++) rom[i] = img[i];
        for (i = 0; i < ROM_SIZE; i++) if (rom[i] != img[i]) break;
        if (i != ROM_SIZE) {
            if (!Cfg.Int10Low) { wcat(FAIL()->text, LINELEN, L"INT 10h: ROM image did not stick at C0000"); return; }
            wcat(logonly()->text, LINELEN, L"  ROM image did not stick at C0000 (Int10Low does not need it)");
        }
    }
    if (Cfg.Int10Low && !int10_low(img, nm)) return;
    l = HOOK();
    wcat(l->text, LINELEN, Cfg.Int10Low ? L"Video BIOS at 0000:0500 (low memory), VESA 3.0, " : L"Video ROM at C000:0000, VESA 3.0, ");
    dcat(l->text, LINELEN, nm); wcat(l->text, LINELEN, nm == 1 ? L" mode" : L" modes");
    l = logonly(); wcat(l->text, LINELEN, L"  PCI display "); hcat(l->text, LINELEN, vid);
    wcat(l->text, LINELEN, L":"); hcat(l->text, LINELEN, did);
    wcat(l->text, LINELEN, L", "); dcat(l->text, LINELEN, pitch); wcat(l->text, LINELEN, L" bytes per line");
    for (i = 0; i < nm; i++) {
        l = INFO();
        wcat(l->text, LINELEN, L"          mode "); hcat(l->text, LINELEN, modes[i]); wcat(l->text, LINELEN, L": ");
        if (modes[i] == 0x140) { dcat(l->text, LINELEN, Cfg.ResW); wcat(l->text, LINELEN, L"x"); dcat(l->text, LINELEN, Cfg.ResH); wcat(l->text, LINELEN, L"x32 (window)"); }
        else { dcat(l->text, LINELEN, Fb.w); wcat(l->text, LINELEN, L"x"); dcat(l->text, LINELEN, Fb.h); wcat(l->text, LINELEN, L"x32 (full screen)"); }
    }

    /* vectors: INT 10h and INT 6Dh -> C000:handler; BIOS data area: 80x25 colour text */
    {
        volatile UINT8 *low = (volatile UINT8 *)LowBase;
        UINT32 vec = Cfg.Int10Low ? L_CODE : 0xC0000000u | R_CODE;
        UINT32 old = *(volatile UINT32 *)(low + 0x40);
        *(volatile UINT32 *)(low + 0x10 * 4) = vec;
        *(volatile UINT32 *)(low + 0x6D * 4) = vec;
        low[0x449] = 0x03;
        *(volatile UINT16 *)(low + 0x44A) = 80;
        *(volatile UINT16 *)(low + 0x463) = 0x3D4;
        low[0x484] = 24;
        *(volatile UINT16 *)(low + 0x485) = 16;
        if (*(volatile UINT32 *)(low + 0x40) != vec) { wcat(FAIL()->text, LINELEN, L"INT 10h: vector table at 0 is not writable"); return; }
        l = HOOK();
        wcat(l->text, LINELEN, Cfg.Int10Low ? L"INT 10h vector -> 0000:0500" : L"INT 10h vector -> C000:0700");
        l = logonly(); wcat(l->text, LINELEN, L"  was "); hcat(l->text, LINELEN, old);
    }
    wcat(SUCCESS()->text, LINELEN, L"INT 10h / VESA video layer installed");
    Int10Ok = 1;
}

/* ------------------------------------------------------------------ log file */

static void write_log(void)
{
    EFI_FILE *f = 0;
    char *buf;
    UINTN n = 0, cap = MAXLINES * (LINELEN + 16) + 256;
    if (!Root) return;
    if (!Root->Open(Root, &f, in_dir(L"UWE.log"), FILE_READ | FILE_WRITE, 0)) f->Delete(f);   /* start fresh */
    f = 0;
    if (Root->Open(Root, &f, in_dir(L"UWE.log"), FILE_READ | FILE_WRITE | FILE_CREATE, 0)) return;
    buf = pool(cap);
    if (!buf) { f->Close(f); return; }
    for (UINTN i = 0; i < NLines; i++) {
        LINE *l = &Lines[i];
        for (CHAR16 *s = l->tag; *s && n + 4 < cap; s++) buf[n++] = (char)*s;
        if (l->tag[0]) for (UINTN k = wlen(l->tag); k < 10 && n + 4 < cap; k++) buf[n++] = ' ';
        for (CHAR16 *s = l->text; *s && n + 4 < cap; s++) buf[n++] = *s < 128 ? (char)*s : '?';
        buf[n++] = '\r'; buf[n++] = '\n';
    }
    f->Write(f, &n, buf);
    f->Close(f);
    pool_free(buf);
}

/* ------------------------------------------------------------------ keys */

static void wait_key(const CHAR16 *msg)
{
    EFI_INPUT_KEY k;
    UINTN idx;
    EFI_STATUS (*WaitForEvent)(UINTN, EFI_EVENT *, UINTN *) = BS->Fn[BS_WaitForEvent];
    EFI_STATUS (*SetWatchdogTimer)(UINTN, UINT64, UINTN, CHAR16 *) = BS->Fn[BS_SetWatchdogTimer];
    SetWatchdogTimer(0, 0, 0, 0);                        /* no firmware reset while waiting */
    while (ST->ConIn->ReadKeyStroke(ST->ConIn, &k) == EFI_SUCCESS) ;   /* drop typed-ahead keys */
    colour(C_YELLOW); out((CHAR16 *)msg); colour(C_GREY);
    WaitForEvent(1, &ST->ConIn->WaitForKey, &idx);
    ST->ConIn->ReadKeyStroke(ST->ConIn, &k);
    out(L"\r\n");
}

/* ------------------------------------------------------------------ chain */

/* loads path; with src, loads that buffer but names it path (ChainAsSelf) */
static EFI_STATUS chain(const CHAR16 *path, void *src, UINTN srcSize, EFI_HANDLE *child)
{
    EFI_LOADED_IMAGE *li = 0;
    EFI_DEVICE_PATH *dp = 0;
    EFI_STATUS (*LoadImage)(UINT8, EFI_HANDLE, void *, void *, UINTN, EFI_HANDLE *) = BS->Fn[BS_LoadImage];
    EFI_STATUS st;
    UINTN dlen = 0, plen = wlen(path), flen = 4 + (plen + 1) * 2;
    UINT8 *buf, *f, *e;

    *child = 0;
    if ((st = bs_handle(Image, &LOADED_IMAGE_GUID, (void **)&li))) return st;
    if ((st = bs_handle(li->DeviceHandle, &DEVICE_PATH_GUID, (void **)&dp))) return st;
    for (EFI_DEVICE_PATH *n = dp; !(n->Type == 0x7f && n->SubType == 0xff); ) {
        UINTN l = n->Length[0] | (n->Length[1] << 8);
        if (l < 4) break;
        dlen += l;
        n = (EFI_DEVICE_PATH *)((UINT8 *)n + l);
    }
    buf = pool(dlen + flen + 4);
    if (!buf) return EFIERR(9);
    memcpy(buf, dp, dlen);
    f = buf + dlen;
    f[0] = 4; f[1] = 4; f[2] = (UINT8)flen; f[3] = (UINT8)(flen >> 8);
    memcpy(f + 4, path, (plen + 1) * 2);
    e = f + flen; e[0] = 0x7f; e[1] = 0xff; e[2] = 4; e[3] = 0;
    st = LoadImage(0, Image, buf, src, srcSize, child);
    pool_free(buf);
    return st;
}

/* whole file into a pool buffer (for ChainAsSelf) */
static void *read_whole(const CHAR16 *path, UINTN *size)
{
    EFI_FILE *f = 0;
    UINT64 end = 0;
    UINTN n;
    void *buf;
    *size = 0;
    if (!Root || Root->Open(Root, &f, (CHAR16 *)path, FILE_READ, 0)) return 0;
    if (f->SetPosition(f, ~0ULL) || f->GetPosition(f, &end) || !end || end > 0x4000000 || f->SetPosition(f, 0)) { f->Close(f); return 0; }
    n = (UINTN)end;
    buf = pool(n);
    if (buf && (f->Read(f, &n, buf) || n != end)) { pool_free(buf); buf = 0; }
    f->Close(f);
    if (buf) *size = n;
    return buf;
}

/* the boot manager to start: "<own name>.bak", else the usual names */
static CHAR16 Target[64], TargetPath[300], Wanted[64];

static int find_target(void)
{
    static const CHAR16 *fallback[] = { L"bootmgfw.bak", L"bootx64.bak" };
    UINTN n = wlen(SelfName);
    Target[0] = 0;
    if (n > 4 && wieq(SelfName + n - 4, L".efi")) {
        memcpy(Target, SelfName, (n - 4) * 2);
        Target[n - 4] = 0;
        wcat(Target, 64, L".bak");
    } else if (n) {
        wcat(Target, 64, SelfName);
        wcat(Target, 64, L".bak");
    }
    memcpy(Wanted, Target, sizeof(Wanted));
    if (Target[0] && file_exists(in_dir(Target))) goto found;
    for (int i = 0; i < 2; i++) {
        Target[0] = 0;
        wcat(Target, 64, fallback[i]);
        if (file_exists(in_dir(Target))) goto found;
    }
    Target[0] = 0;
    return 0;
found:
    TargetPath[0] = 0;
    wcat(TargetPath, 300, in_dir(Target));
    return 1;
}

/* ------------------------------------------------------------------ main */

EFI_STATUS efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *st)
{
    LINE *l;
    EFI_HANDLE child = 0;
    EFI_STATUS r;
    int haveTarget;
    UINTN delay;

    ST = st; BS = st->BootServices; Image = image;
    (void)uwe_marker;

    get_self();
    open_root();
    load_ini();
    haveTarget = find_target();

    /* log: title, underline, description, settings, then the work */
    l = line(C_WHITE, 0); l->header = 1; wcat(l->text, LINELEN, UWE_TITLE);
    l = line(C_WHITE, 0); l->header = 1;
    for (UINTN i = 0; i < wlen(UWE_TITLE) && i + 1 < LINELEN; i++) l->text[i] = '=';
    l = line(C_GREY, 0); wcat(l->text, LINELEN, UWE_DESC);
    {
        UINTN bodyStart = NLines;
        if (haveTarget && IniFound) {
            l = SUCCESS(); wcat(l->text, LINELEN, L"Found "); wcat(l->text, LINELEN, Target); wcat(l->text, LINELEN, L" and UWE.ini - Settings Loaded");
        } else if (haveTarget) {
            l = SUCCESS(); wcat(l->text, LINELEN, L"Found "); wcat(l->text, LINELEN, Target); wcat(l->text, LINELEN, L" - UWE.ini not found, default settings");
        } else {
            l = FAIL(); wcat(l->text, LINELEN, L"No boot manager to start: ");
            wcat(l->text, LINELEN, Wanted[0] ? Wanted : L"<name>.bak");
            wcat(l->text, LINELEN, L" not found in "); wcat(l->text, LINELEN, SelfDir);
        }
        l = INFO(); wcat(l->text, LINELEN, L"          Running as "); wcat(l->text, LINELEN, SelfPath[0] ? SelfPath : L"(unknown path)");
        l = INFO();
        wcat(l->text, LINELEN, L"          Firmware: "); wcat(l->text, LINELEN, ST->FirmwareVendor ? ST->FirmwareVendor : L"?");
        wcat(l->text, LINELEN, L", UEFI "); dcat(l->text, LINELEN, ST->Hdr.Revision >> 16);
        wcat(l->text, LINELEN, L"."); dcat(l->text, LINELEN, (ST->Hdr.Revision & 0xFFFF) / 10);
        l = logonly();
        wcat(l->text, LINELEN, L"Firmware rev "); hcat(l->text, LINELEN, ST->FirmwareRevision);
        l = logonly();
        wcat(l->text, LINELEN, L"Settings: Verbose="); dcat(l->text, LINELEN, Cfg.Verbose);
        wcat(l->text, LINELEN, L" Madt="); dcat(l->text, LINELEN, Cfg.Madt);
        wcat(l->text, LINELEN, L" GopWindow="); dcat(l->text, LINELEN, Cfg.GopWindow);
        wcat(l->text, LINELEN, L" Resolution="); dcat(l->text, LINELEN, Cfg.ResW); wcat(l->text, LINELEN, L"x"); dcat(l->text, LINELEN, Cfg.ResH);
        wcat(l->text, LINELEN, L" Int10="); dcat(l->text, LINELEN, Cfg.Int10);
        if (Cfg.Int10Low) wcat(l->text, LINELEN, L" Int10Low=1");
        if (Cfg.ChainAsSelf) wcat(l->text, LINELEN, L" ChainAsSelf=1");
        if (Cfg.GopAllOutputs) wcat(l->text, LINELEN, L" GopAllOutputs=1");
        if (Cfg.GopStrictBlt) wcat(l->text, LINELEN, L" GopStrictBlt=1");
        if (!Cfg.PassOptions) wcat(l->text, LINELEN, L" PassOptions=0");
        if (IniBad) { wcat(l->text, LINELEN, L" ("); dcat(l->text, LINELEN, IniBad); wcat(l->text, LINELEN, L" unknown or bad lines ignored)"); }

        /* work */
        if (Cfg.Madt) do_madt();
        else { blank(); wcat(INFO()->text, LINELEN, L"MADT patch off (Madt=0)"); }
        do_gop();
        do_int10();

        blank();
        if (haveTarget) {
            void *src = 0;
            UINTN srcSize = 0;
            if (Cfg.ChainAsSelf) {
                src = read_whole(TargetPath, &srcSize);
                if (!src) wcat(FAIL()->text, LINELEN, L"ChainAsSelf: could not read the .bak - loading it by its own name");
            }
            r = chain(src ? SelfPath : TargetPath, src, srcSize, &child);
            if (src) pool_free(src);
            if (r) {
                l = FAIL(); wcat(l->text, LINELEN, L"Could not load "); wcat(l->text, LINELEN, TargetPath);
                wcat(l->text, LINELEN, L" ("); hcat(l->text, LINELEN, r); wcat(l->text, LINELEN, L")");
            } else {
                EFI_LOADED_IMAGE *mine = 0, *its = 0;
                l = ACTION(); wcat(l->text, LINELEN, L"Loaded "); wcat(l->text, LINELEN, TargetPath);
                if (src) { wcat(l->text, LINELEN, L" as "); wcat(l->text, LINELEN, SelfName); }
                if (Cfg.PassOptions && !bs_handle(Image, &LOADED_IMAGE_GUID, (void **)&mine) && mine &&
                    !bs_handle(child, &LOADED_IMAGE_GUID, (void **)&its) && its) {
                    its->LoadOptions = mine->LoadOptions;
                    its->LoadOptionsSize = mine->LoadOptionsSize;
                    l = logonly(); wcat(l->text, LINELEN, L"Load options passed on: ");
                    dcat(l->text, LINELEN, mine->LoadOptionsSize); wcat(l->text, LINELEN, L" bytes");
                    if (mine->LoadOptionsSize >= 7 && mine->LoadOptions && sig_eq(mine->LoadOptions, "WINDOWS"))
                        wcat(l->text, LINELEN, L" (Windows Boot Manager entry)");
                }
                l = SUCCESS(); wcat(l->text, LINELEN, L"Starting Windows Boot Manager");
            }
        } else {
            r = EFI_NOT_FOUND;
        }

        if (Cfg.LogFile) write_log();

        /* ---- the screen ----
         * every mode: title + underline, then HeaderTime seconds
         *   1-3 add the description, 2-3 add "Verbose Mode Enabled"
         * 0: "[SUCCESS] Settings Loaded - Starting OS", 1 second, boot
         * 1: "[SUCCESS] MADT patched | GOP ... window | Int10h video - Starting OS", 1 second, boot
         * 2: the full log scrolls over VerboseTime seconds, 1 second, boot
         * 3: the full log, then "Press any key"
         * a [FAIL] is always shown; with 2 it waits for a key; with no boot manager it always stops */
        ST->ConOut->EnableCursor(ST->ConOut, 0);
        colour(C_GREY);
        ST->ConOut->ClearScreen(ST->ConOut);
        show_line(&Lines[0]);
        show_line(&Lines[1]);
        if (Cfg.Verbose >= 1) show_line(&Lines[2]);
        if (Cfg.Verbose >= 2) { colour(C_CYAN); out(L"Verbose Mode Enabled\r\n"); colour(C_GREY); }
        stall_us((UINTN)Cfg.HeaderTime * 1000000);

        if (Cfg.Verbose >= 2) {
            UINTN cnt = 0;
            for (UINTN i = bodyStart; i < NLines; i++) if (!Lines[i].logonly) cnt++;
            delay = cnt ? (UINTN)Cfg.VerboseTime * 1000000 / cnt : 0;
            out(L"\r\n");
            for (UINTN i = bodyStart; i < NLines; i++) if (!Lines[i].logonly) { show_line(&Lines[i]); stall_us(delay); }
        } else {
            LINE fin;
            for (UINTN i = bodyStart; i < NLines; i++) if (Lines[i].tagColour == C_RED) show_line(&Lines[i]);
            memset(&fin, 0, sizeof(fin));
            if (haveTarget && !r) {
                fin.tagColour = C_GREEN; wcat(fin.tag, 12, L"[SUCCESS]");
                if (Cfg.Verbose == 0) {
                    wcat(fin.text, LINELEN, IniFound ? L"Settings Loaded - Starting OS" : L"Default Settings - Starting OS");
                } else {
                    int parts = 0;
                    if (Cfg.Madt && MadtN && !MadtFailed) { wcat(fin.text, LINELEN, L"MADT patched"); parts++; }
                    if (NHooks) {
                        if (parts++) wcat(fin.text, LINELEN, L" | ");
                        wcat(fin.text, LINELEN, L"GOP "); dcat(fin.text, LINELEN, Cfg.ResW); wcat(fin.text, LINELEN, L"x");
                        dcat(fin.text, LINELEN, Cfg.ResH); wcat(fin.text, LINELEN, L" window");
                    }
                    if (Int10Ok) { if (parts++) wcat(fin.text, LINELEN, L" | "); wcat(fin.text, LINELEN, L"Int10h video"); }
                    wcat(fin.text, LINELEN, parts ? L" - Starting OS" : L"Starting OS");
                }
                show_line(&fin);
            }
        }
    }

    if (!haveTarget || r) {
        wait_key(L"\r\nWindows can't be started. Press any key to return to the firmware...");
        return r ? r : EFI_NOT_FOUND;
    }
    if (Cfg.Verbose == 3) wait_key(L"\r\nPress any key to continue...");
    else if (Failed && Cfg.Verbose == 2) wait_key(L"\r\nA step failed (see above). Press any key to continue booting...");
    else stall_us(1000000);

    colour(C_GREY);
    if (Root) { Root->Close(Root); Root = 0; }     /* hand over the volume closed */
    {
        EFI_STATUS (*StartImage)(EFI_HANDLE, UINTN *, CHAR16 **) = BS->Fn[BS_StartImage];
        r = StartImage(child, 0, 0);
    }
    /* only gets here if the boot manager returned */
    colour(C_RED); out(L"\r\n[FAIL]    "); colour(C_GREY);
    out(L"Windows Boot Manager stopped with error "); { CHAR16 b[24] = {0}; hcat(b, 24, r); out(b); } out(L"\r\n");
    wait_key(L"Press any key to return to the firmware...");
    return r;
}
