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
typedef int                INT32;
typedef UINT64             UINTN;
typedef UINT64             EFI_STATUS;
typedef void              *EFI_HANDLE;
typedef void              *EFI_EVENT;
typedef unsigned short     CHAR16;

#define UWE_TITLE    L"UltraWinEFI Loader - Version 2.0 - www.powerblastx.com/software"
#define UWE_DESC     L"A UEFI Boot Loader for legacy Windows with MADT/PCAT and Int10h video patches"
/* found by the installer to tell this loader from Microsoft's boot manager */
__attribute__((used)) static const char uwe_marker[] = "UWE-LOADER-MARKER UltraWinEFI 2.0";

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
    int GopAllOutputs, GopStrictBlt, Int10Low, BootMenu, BootMenuTimer;
} Cfg = { 0, 4, 2, 1, 1, 1, 1, 1, 0, 1024, 768, 0, 0, 0, 0, 0 };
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
            else if (key_is(k, kl, "BootMenu"))    Cfg.BootMenu = v != 0;
            else if (key_is(k, kl, "BootMenuTimer")) Cfg.BootMenuTimer = v > 60 ? 60 : v;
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
               prod = put_str(img, &sp, "UltraWinEFI Video"), rev = put_str(img, &sp, "2.0");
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

/* ------------------------------------------------------------------ main menu (2.0)
 * BootMenu=1 (or Esc pressed while UWE starts) shows the Main Menu before any
 * patch is applied: Continue Boot, Custom Boot Manager Path, Settings, Boot
 * Other Device, Exit. The patches run after the choice, so Settings changes
 * apply to this boot and Exit leaves the machine untouched.                  */

#define EFI_BUFFER_TOO_SMALL EFIERR(5)
#define BS_LocateDevicePath  20
#define BY_PROTOCOL          2
#define A_BAR                0x4F            /* white on red */
#define A_LABEL              C_BLUE

typedef struct { INT32 MaxMode, Mode, Attribute, CursorColumn, CursorRow; UINT8 CursorVisible; } TEXT_MODE;
typedef struct { EFI_TABLE_HEADER Hdr; void *Fn[14]; } EFI_RUNTIME_SERVICES;     /* GetVariable = Fn[6] */
typedef struct { UINT64 Size, FileSize, PhysicalSize; UINT8 Times[48]; UINT64 Attribute; CHAR16 FileName[1]; } EFI_FILE_INFO;
typedef struct { UINT64 Size; UINT8 ReadOnly; UINT64 VolumeSize, FreeSpace; UINT32 BlockSize; CHAR16 VolumeLabel[1]; } EFI_FS_INFO;
#define EFI_FILE_DIRECTORY 0x10ULL

static const EFI_GUID FILE_INFO_GUID  = {0x09576e92, 0x6d3f, 0x11d2, {0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static const EFI_GUID FS_INFO_GUID    = {0x09576e93, 0x6d3f, 0x11d2, {0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static const EFI_GUID BLOCK_IO_GUID   = {0x964e5b21, 0x6459, 0x11d2, {0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static const EFI_GUID GLOBAL_VAR_GUID = {0x8be4df61, 0x93ca, 0x11d2, {0xaa,0x0d,0x00,0xe0,0x98,0x03,0x2b,0x8c}};

static int MenuShown;                   /* the menu was on screen this boot */
static CHAR16 Arrow[3] = { 0x25BA, ' ', 0 };   /* > if the firmware's font has no solid arrowhead */
static UINTN Cols = 80, Rows = 25;

/* what to start: the normal .bak, a file on some volume, or a firmware boot entry */
static struct {
    int kind;                           /* 0 = normal, 1 = file on a volume, 2 = device path */
    EFI_HANDLE dev;                     /* kind 1 */
    CHAR16 path[260];                   /* kind 1: \dir\file.efi */
    void *dp;                           /* kind 2: full device path */
    void *opt; UINT32 optLen;           /* kind 2: the entry's optional data (load options) */
    CHAR16 desc[LINELEN];               /* for the log: fs1:\EFI\Boot\bootx64.efi, entry name */
} Choice;

/* ---- small helpers */

static void wcpy(CHAR16 *d, UINTN cap, const CHAR16 *s) { d[0] = 0; wcat(d, cap, s); }
static int wicmp(const CHAR16 *a, const CHAR16 *b)
{
    for (;; a++, b++) {
        CHAR16 x = lower(*a), y = lower(*b);
        if (x != y || !x) return (int)x - (int)y;
    }
}
static void pad(CHAR16 *d, UINTN cap, UINTN to) { UINTN n = wlen(d); while (n < to && n + 1 < cap) d[n++] = ' '; d[n] = 0; }
static CHAR16 *hex4(UINT16 v)
{
    static CHAR16 b[5];
    for (int i = 0; i < 4; i++) b[i] = L"0123456789ABCDEF"[(v >> (12 - 4 * i)) & 15];
    b[4] = 0;
    return b;
}

/* ---- screen */

static void scr_init(void)
{
    TEXT_MODE *m = ST->ConOut->Mode;
    UINTN c = 0, r = 0;
    Cols = 80; Rows = 25;
    if (m && !ST->ConOut->QueryMode(ST->ConOut, (UINTN)m->Mode, &c, &r) && c >= 40 && r >= 12) { Cols = c; Rows = r; }
    if (Cols > 200) Cols = 200;
    if (ST->ConOut->TestString && ST->ConOut->TestString(ST->ConOut, Arrow) != EFI_SUCCESS) Arrow[0] = '>';
}
static void at(UINTN col, UINTN row) { ST->ConOut->SetCursorPosition(ST->ConOut, col, row); }
/* text at col,row in attr; never writes the very last cell (that would scroll) */
static void put_at(UINTN col, UINTN row, UINTN attr, const CHAR16 *s)
{
    CHAR16 b[204];
    UINTN max = Cols - col - (row == Rows - 1 ? 1 : 0), n = 0;
    if (col >= Cols) return;
    while (s[n] && n < max && n < 200) { b[n] = s[n]; n++; }
    b[n] = 0;
    at(col, row); colour(attr); out(b);
}
static void clear_row(UINTN row)
{
    CHAR16 b[204]; UINTN n = Cols - (row == Rows - 1 ? 1 : 0), i;
    for (i = 0; i < n && i < 200; i++) b[i] = ' ';
    b[i] = 0;
    at(0, row); colour(C_GREY); out(b);
}
static void draw_header(const CHAR16 *title)
{
    CHAR16 u[LINELEN];
    UINTN i;
    colour(C_GREY);
    ST->ConOut->ClearScreen(ST->ConOut);
    put_at(0, 0, C_WHITE, UWE_TITLE);
    for (i = 0; i < wlen(UWE_TITLE) && i + 1 < LINELEN; i++) u[i] = '=';
    u[i] = 0;
    put_at(0, 1, C_WHITE, u);
    put_at(0, 2, C_GREY, UWE_DESC);
    put_at(0, 3, C_CYAN, title);
}
/* "Key Text   Key Text ..." on one row: pairs[0]=key, pairs[1]=text, ..., 0 */
static UINTN draw_keys(UINTN row, const CHAR16 *const *pairs)
{
    UINTN col = 0;
    clear_row(row);
    for (int i = 0; pairs[i]; i += 2) {
        put_at(col, row, C_YELLOW, pairs[i]); col += wlen(pairs[i]) + 1;
        put_at(col, row, C_GREY, pairs[i + 1]); col += wlen(pairs[i + 1]) + 3;
    }
    return col;
}
static void draw_info(UINTN row, const CHAR16 *label, const CHAR16 *text, UINTN attr)
{
    clear_row(row);
    if (label && label[0]) { put_at(0, row, A_LABEL, label); put_at(14, row, attr, text ? text : L""); }
    else put_at(0, row, attr, text ? text : L"");
}

/* ---- keys */

enum { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_BACK, K_HOME, K_END, K_PGUP, K_PGDN, K_TIMEOUT, K_OTHER };
static int read_key(EFI_INPUT_KEY *k)
{
    if (ST->ConIn->ReadKeyStroke(ST->ConIn, k)) return K_NONE;
    switch (k->ScanCode) {
    case 1: return K_UP;    case 2: return K_DOWN;  case 3: return K_RIGHT; case 4: return K_LEFT;
    case 5: return K_HOME;  case 6: return K_END;   case 9: return K_PGUP;  case 10: return K_PGDN;
    case 0x17: return K_ESC;
    }
    if (k->UnicodeChar == 13 || k->UnicodeChar == 10) return K_ENTER;
    if (k->UnicodeChar == 8) return K_BACK;
    if (k->UnicodeChar == 27) return K_ESC;
    return K_OTHER;
}
/* waits for a key; with secs > 0 counts down on row/col and returns K_TIMEOUT */
static int get_key(UINTN secs, UINTN row, UINTN col)
{
    EFI_INPUT_KEY k;
    int r;
    if (!secs) {
        UINTN idx;
        EFI_STATUS (*WaitForEvent)(UINTN, EFI_EVENT *, UINTN *) = BS->Fn[BS_WaitForEvent];
        for (;;) {
            if ((r = read_key(&k)) != K_NONE) return r;
            WaitForEvent(1, &ST->ConIn->WaitForKey, &idx);
        }
    }
    for (UINTN s = secs; s > 0; s--) {
        CHAR16 b[48]; b[0] = 0;
        wcat(b, 48, L"Continue Boot in "); dcat(b, 48, s); wcat(b, 48, s == 1 ? L" second " : L" seconds");
        put_at(col, row, C_CYAN, b);
        for (int t = 0; t < 20; t++) {
            if ((r = read_key(&k)) != K_NONE) {
                CHAR16 sp[48]; UINTN i;
                for (i = 0; i < 47; i++) sp[i] = ' ';
                sp[i] = 0;
                put_at(col, row, C_GREY, sp);
                return r;
            }
            stall_us(50000);
        }
    }
    return K_TIMEOUT;
}

/* ---- list screen: title, items (some are headings), info lines, keys */

#define MAXITEMS 200
typedef struct { CHAR16 text[100]; UINT8 heading; UINT8 dim; } ITEM;

typedef struct {
    const CHAR16 *title;
    ITEM *it; int n;
    const CHAR16 *l1, *t1; UINTN a1;        /* rows-3 */
    const CHAR16 *l2, *t2; UINTN a2;        /* rows-2 */
    const CHAR16 *const *keys;              /* rows-1 */
    const CHAR16 *const *help;              /* per item: replaces line 1 when set */
    UINTN timeout;                          /* main menu only */
} LIST;

static UINTN bar_width(LIST *L)
{
    UINTN w = 28;
    for (int i = 0; i < L->n; i++) if (!L->it[i].heading && wlen(L->it[i].text) + 4 > w) w = wlen(L->it[i].text) + 4;
    if (w > Cols - 4) w = Cols - 4;
    return w;
}
static void draw_item(LIST *L, int i, int top, int sel, UINTN w)
{
    UINTN row = 4 + (UINTN)(i - top);
    CHAR16 b[204];
    if (L->it[i].heading) { clear_row(row); put_at(0, row, C_CYAN, L->it[i].text); return; }
    b[0] = 0;
    wcat(b, 204, i == sel ? Arrow : L"  ");
    wcat(b, 204, L->it[i].text);
    if (i == sel) { pad(b, 204, w); clear_row(row); put_at(2, row, A_BAR, b); }
    else { clear_row(row); put_at(2, row, L->it[i].dim ? C_GREY : C_WHITE, b); }
}
static void draw_help(LIST *L, int sel)
{
    if (L->help && sel >= 0 && L->help[sel]) draw_info(Rows - 3, 0, L->help[sel], C_GREY);
    else draw_info(Rows - 3, L->l1, L->t1, L->a1);
}
/* runs the list; *sel in/out. Returns the key that ended it (Enter, Esc, Left, Right, Back, Timeout) */
static int list_run(LIST *L, int *sel)
{
    int vis = (int)Rows - 4 - 4, top = 0, s = *sel, k;
    UINTN w = bar_width(L), kc;
    if (vis < 3) vis = 3;
    if (s < 0 || s >= L->n || L->it[s].heading) { for (s = 0; s < L->n && L->it[s].heading; s++) ; }
    if (s >= L->n) s = -1;                          /* nothing to select */
    draw_header(L->title);
    for (;;) {
        if (s >= 0 && s < top) top = s;
        if (s >= top + vis) top = s - vis + 1;
        if (top > 0 && L->it[top - 1].heading && s - (top - 1) < vis) top--;
        for (int i = 0; i < vis; i++) { if (top + i < L->n) draw_item(L, top + i, top, s, w); else clear_row(4 + (UINTN)i); }
        draw_help(L, s);
        draw_info(Rows - 2, L->l2, L->t2, L->a2);
        kc = draw_keys(Rows - 1, L->keys);
        for (;;) {
            int old = s, oldtop = top;
            k = get_key(L->timeout, Rows - 1, kc);
            L->timeout = 0;                              /* a key (or the timer) ends the countdown */
            if (k == K_UP || k == K_DOWN || k == K_HOME || k == K_END || k == K_PGUP || k == K_PGDN) {
                int step = (k == K_UP || k == K_PGUP || k == K_HOME) ? -1 : 1;
                int moves = (k == K_PGUP || k == K_PGDN) ? vis - 1 : (k == K_HOME || k == K_END) ? MAXITEMS : 1;
                for (int m = 0; m < moves; m++) {
                    int t = s + step;
                    while (t >= 0 && t < L->n && L->it[t].heading) t += step;
                    if (t < 0 || t >= L->n) break;
                    s = t;
                }
                if (s < top || s >= top + vis || (top > 0 && L->it[top - 1].heading && s == top)) {
                    if (s < top) top = s;
                    if (s >= top + vis) top = s - vis + 1;
                    if (top != oldtop) break;                /* scrolled: full redraw */
                }
                if (s != old) { draw_item(L, old, top, s, w); draw_item(L, s, top, s, w); draw_help(L, s); }
                continue;
            }
            if (k == K_OTHER || k == K_NONE) continue;
            *sel = s;
            return k;
        }
    }
}

/* ---- device paths */

static UINTN dp_nlen(const UINT8 *n) { return (UINTN)(n[2] | (n[3] << 8)); }
static int dp_end(const UINT8 *n) { return n[0] == 0x7f && n[1] == 0xff; }
static UINTN dp_size(const void *dp)            /* without the end node */
{
    const UINT8 *n = dp; UINTN s = 0;
    while (!dp_end(n)) { UINTN l = dp_nlen(n); if (l < 4) break; s += l; n += l; }
    return s;
}
static void *dp_join(const void *a, UINTN alen, const void *b, UINTN blen)   /* a + b + end */
{
    UINT8 *r = pool(alen + blen + 4);
    if (!r) return 0;
    memcpy(r, a, alen); memcpy(r + alen, b, blen);
    r[alen + blen] = 0x7f; r[alen + blen + 1] = 0xff; r[alen + blen + 2] = 4; r[alen + blen + 3] = 0;
    return r;
}
static void *dp_file(const void *dev, const CHAR16 *path)                    /* device path + file node */
{
    UINTN dl = dp_size(dev), pl = wlen(path), fl = 4 + (pl + 1) * 2;
    UINT8 *f = pool(fl), *r;
    if (!f) return 0;
    f[0] = 4; f[1] = 4; f[2] = (UINT8)fl; f[3] = (UINT8)(fl >> 8);
    memcpy(f + 4, path, (pl + 1) * 2);
    r = dp_join(dev, dl, f, fl);
    pool_free(f);
    return r;
}
static EFI_STATUS handles(const EFI_GUID *g, UINTN *n, EFI_HANDLE **h)
{
    EFI_STATUS (*LocateHandleBuffer)(UINT32, const EFI_GUID *, void *, UINTN *, EFI_HANDLE **) = BS->Fn[BS_LocateHandleBuffer];
    *n = 0; *h = 0;
    return LocateHandleBuffer(BY_PROTOCOL, g, 0, n, h);
}
/* "USB  part 2", "NVMe", "CD/DVD" ... from a volume's device path */
static void dp_describe(const void *dp, CHAR16 *d, UINTN cap)
{
    const UINT8 *n = dp;
    const CHAR16 *bus = 0;
    UINT32 part = 0; int cd = 0;
    while (!dp_end(n)) {
        UINTN l = dp_nlen(n);
        if (l < 4) break;
        if (n[0] == 3) {
            switch (n[1]) {
            case 0x05: case 0x0F: case 0x10: bus = L"USB"; break;
            case 0x17: bus = L"NVMe"; break;
            case 0x12: if (!bus) bus = L"SATA"; break;
            case 0x1D: bus = L"eMMC"; break;
            case 0x1A: bus = L"SD"; break;
            case 0x01: if (!bus) bus = L"IDE"; break;
            case 0x02: if (!bus) bus = L"SCSI"; break;
            }
        }
        if (n[0] == 4 && n[1] == 1 && l >= 8) part = n[4] | (n[5] << 8) | ((UINT32)n[6] << 16) | ((UINT32)n[7] << 24);
        if (n[0] == 4 && n[1] == 2) cd = 1;
        n += l;
    }
    d[0] = 0;
    wcat(d, cap, cd ? L"CD/DVD" : bus ? bus : L"Disk");
    if (part) { pad(d, cap, 6); wcat(d, cap, L"part "); dcat(d, cap, part); }
}

/* ---- volumes */

#define MAXVOL 32
static struct { EFI_HANDLE h; CHAR16 name[8]; CHAR16 desc[90]; int self; } Vol[MAXVOL];
static int NVol;

static void scan_volumes(void)
{
    UINTN n = 0;
    EFI_HANDLE *hb = 0;
    EFI_LOADED_IMAGE *li = 0;
    bs_handle(Image, &LOADED_IMAGE_GUID, (void **)&li);
    NVol = 0;
    if (handles(&SFS_GUID, &n, &hb) || !hb) return;
    for (UINTN i = 0; i < n && NVol < MAXVOL; i++) {
        EFI_SFS *fs = 0; EFI_FILE *r = 0; void *dp = 0;
        CHAR16 *d = Vol[NVol].desc;
        if (bs_handle(hb[i], &SFS_GUID, (void **)&fs) || !fs) continue;
        Vol[NVol].h = hb[i];
        Vol[NVol].self = li && li->DeviceHandle == hb[i];
        Vol[NVol].name[0] = 0; wcat(Vol[NVol].name, 8, L"fs"); dcat(Vol[NVol].name, 8, (UINT64)NVol); wcat(Vol[NVol].name, 8, L":");
        d[0] = 0;
        if (!bs_handle(hb[i], &DEVICE_PATH_GUID, &dp) && dp) dp_describe(dp, d, 90); else wcat(d, 90, L"Disk");
        pad(d, 90, 16);
        if (!fs->OpenVolume(fs, &r) && r) {
            UINT64 buf[64];
            UINTN sz = sizeof(buf);
            EFI_FS_INFO *fi = (EFI_FS_INFO *)buf;
            if (!r->GetInfo || r->GetInfo(r, (EFI_GUID *)&FS_INFO_GUID, &sz, fi)) fi = 0;
            if (fi) {
                CHAR16 lab[40]; lab[0] = 0;
                wcat(lab, 33, fi->VolumeLabel[0] ? fi->VolumeLabel : L"(no label)");
                wcat(d, 90, lab); pad(d, 90, 34);
                UINT64 mb = fi->VolumeSize / (1024 * 1024);
                if (mb >= 1024) { dcat(d, 90, mb / 1024); wcat(d, 90, L"."); dcat(d, 90, (mb % 1024) * 10 / 1024); wcat(d, 90, L" GB"); }
                else { dcat(d, 90, mb); wcat(d, 90, L" MB"); }
            }
            r->Close(r);
        }
        if (Vol[NVol].self) { pad(d, 90, 44); wcat(d, 90, L"(UWE)"); }
        NVol++;
    }
    pool_free(hb);
}
static EFI_FILE *vol_root(EFI_HANDLE h)
{
    EFI_SFS *fs = 0; EFI_FILE *r = 0;
    if (bs_handle(h, &SFS_GUID, (void **)&fs) || !fs || fs->OpenVolume(fs, &r)) return 0;
    return r;
}
static int vol_has(EFI_HANDLE h, const CHAR16 *path)
{
    EFI_FILE *r = vol_root(h), *f = 0;
    int ok = 0;
    if (!r) return 0;
    if (!r->Open(r, &f, (CHAR16 *)path, FILE_READ, 0)) { ok = 1; f->Close(f); }
    r->Close(r);
    return ok;
}

/* ---- Custom Boot Manager Path: volume list, then folders */

static const CHAR16 *const KeysList[] = { L"Up/Down", L"Select", L"Enter", L"Choose", L"Esc", L"Back", 0 };
static const CHAR16 *const KeysDir[]  = { L"Up/Down", L"Select", L"Enter", L"Open / Boot", L"Backspace", L"Up a folder", L"Esc", L"Back", 0 };

static int ends_with(const CHAR16 *s, const CHAR16 *e)
{ UINTN a = wlen(s), b = wlen(e); return a >= b && wieq(s + a - b, e); }

typedef struct { CHAR16 name[90]; int dir; } DENT;

static int read_dir(EFI_FILE *dir, DENT *e, int max)
{
    UINTN cap = 1024, n;
    UINT8 *buf = pool(cap);
    int cnt = 0;
    if (!buf) return 0;
    dir->SetPosition(dir, 0);
    for (;;) {
        EFI_STATUS st;
        n = cap;
        st = dir->Read(dir, &n, buf);
        if (st == EFI_BUFFER_TOO_SMALL && n > cap && n < 65536) { pool_free(buf); cap = n; buf = pool(cap); if (!buf) return cnt; continue; }
        if (st || !n) break;
        EFI_FILE_INFO *fi = (EFI_FILE_INFO *)buf;
        int isdir = (fi->Attribute & EFI_FILE_DIRECTORY) != 0;
        if (isdir && (wieq(fi->FileName, L".") || wieq(fi->FileName, L".."))) continue;
        if (!isdir && !ends_with(fi->FileName, L".efi") && !ends_with(fi->FileName, L".bak")) continue;
        if (cnt >= max) continue;
        wcpy(e[cnt].name, 90, fi->FileName);
        e[cnt].dir = isdir;
        /* insertion sort: folders first, then by name */
        for (int j = cnt; j > 0; j--) {
            DENT *a = &e[j - 1], *b = &e[j];
            if (a->dir > b->dir || (a->dir == b->dir && wicmp(a->name, b->name) <= 0)) break;
            DENT t = *a; *a = *b; *b = t;
        }
        cnt++;
    }
    pool_free(buf);
    return cnt;
}

/* 1 = a file was picked (Choice filled), 0 = back */
static int browse(void)
{
    static ITEM it[MAXITEMS];
    static DENT de[MAXITEMS];
    int vsel = 0;
    scan_volumes();
    for (;;) {
        LIST L = {0};
        int k, n = 0;
        for (int i = 0; i < NVol && n < MAXITEMS; i++, n++) {
            it[n].heading = 0; it[n].dim = 0;
            wcpy(it[n].text, 100, Vol[i].name); pad(it[n].text, 100, 6); wcat(it[n].text, 100, Vol[i].desc);
        }
        if (!n) { it[0].heading = 1; wcpy(it[0].text, 100, L"  No readable volumes found"); n = 1; }
        L.title = L"Custom Boot Manager Path - choose a volume"; L.it = it; L.n = n;
        L.l1 = L""; L.t1 = L"Only volumes the firmware can read are listed (usually FAT)"; L.a1 = C_GREY;
        L.keys = KeysList;
        k = list_run(&L, &vsel);
        if (k == K_ESC || k == K_BACK || !NVol) return 0;
        if (k != K_ENTER) continue;

        /* folders on volume vsel */
        {
            EFI_HANDLE vh = Vol[vsel].h;
            CHAR16 cur[260], want[90];
            int dsel = 0;
            wcpy(cur, 260, L"\\");
            want[0] = 0;
            for (;;) {
                EFI_FILE *r = vol_root(vh), *d = 0;
                CHAR16 title[300];
                int cnt = 0, up = cur[1] != 0;
                if (r) {
                    if (!up) d = r;
                    else {
                        CHAR16 op[260]; UINTN l;
                        wcpy(op, 260, cur); l = wlen(op);
                        if (l > 1 && op[l - 1] == '\\') op[l - 1] = 0;
                        if (r->Open(r, &d, op, FILE_READ, 0)) d = 0;
                    }
                    if (d) cnt = read_dir(d, de + up, MAXITEMS - 1);
                    if (d && d != r) d->Close(d);
                    r->Close(r);
                }
                n = 0;
                if (up) { it[n].heading = 0; it[n].dim = 1; wcpy(it[n].text, 100, L"..\\"); n++; de[0].dir = 2; }
                for (int i = 0; i < cnt; i++, n++) {
                    it[n].heading = 0; it[n].dim = de[n].dir != 0;
                    wcpy(it[n].text, 100, de[n].name);
                    if (de[n].dir) wcat(it[n].text, 100, L"\\");
                }
                if (!n) { it[0].heading = 1; wcpy(it[0].text, 100, L"  No folders or .efi / .bak files here"); n = 1; }
                if (want[0]) {                                  /* came up from this folder: bar on it */
                    for (int i = up; i < n; i++) if (de[i].dir == 1 && wieq(de[i].name, want)) { dsel = i; break; }
                    want[0] = 0;
                }
                wcpy(title, 300, Vol[vsel].name); wcat(title, 300, cur);
                {
                    LIST D = {0};
                    D.title = title; D.it = it; D.n = n;
                    D.l1 = L""; D.t1 = L"Folders and .efi / .bak files - the patches are applied to what you start"; D.a1 = C_GREY;
                    D.keys = KeysDir;
                    k = list_run(&D, &dsel);
                }
                if (k == K_ESC) break;
                if (k == K_BACK || (k == K_ENTER && up && dsel == 0)) {
                    if (!up) break;
                    UINTN l = wlen(cur);
                    if (l > 1) cur[--l] = 0;                     /* drop the trailing \ */
                    while (l > 1 && cur[l - 1] != '\\') l--;
                    wcpy(want, 90, cur + l);                     /* the folder we leave */
                    cur[l] = 0;
                    dsel = 0;
                    continue;
                }
                if (k != K_ENTER || dsel < 0 || it[dsel].heading) continue;
                if (de[dsel].dir == 1) {
                    wcat(cur, 260, de[dsel].name); wcat(cur, 260, L"\\");
                    dsel = 1;                                    /* first entry after ..\ */
                    continue;
                }
                Choice.kind = 1;
                Choice.dev = vh;
                wcpy(Choice.path, 260, cur); wcat(Choice.path, 260, de[dsel].name);
                wcpy(Choice.desc, LINELEN, Vol[vsel].name); wcat(Choice.desc, LINELEN, Choice.path);
                return 1;
            }
        }
    }
}

/* ---- Boot Other Device: firmware boot entries + drives with \EFI\Boot\bootx64.efi */

static void *get_var(const CHAR16 *name, UINTN *size)
{
    EFI_RUNTIME_SERVICES *rt = ST->RuntimeServices;
    EFI_STATUS (*GetVariable)(CHAR16 *, const EFI_GUID *, UINT32 *, UINTN *, void *);
    UINTN n = 0; UINT32 at_ = 0; void *b;
    *size = 0;
    if (!rt) return 0;
    GetVariable = rt->Fn[6];
    if (GetVariable((CHAR16 *)name, &GLOBAL_VAR_GUID, &at_, &n, 0) != EFI_BUFFER_TOO_SMALL || !n || n > 65536) return 0;
    b = pool(n);
    if (!b) return 0;
    if (GetVariable((CHAR16 *)name, &GLOBAL_VAR_GUID, &at_, &n, b)) { pool_free(b); return 0; }
    *size = n;
    return b;
}

/* HD(...) short form -> full path, by the partition signature */
static void *expand_hd(const UINT8 *dp)
{
    UINTN n = 0, rest = dp_size(dp) - dp_nlen(dp);
    EFI_HANDLE *hb = 0;
    void *res = 0;
    if (dp_nlen(dp) < 42 || handles(&BLOCK_IO_GUID, &n, &hb) || !hb) return 0;
    for (UINTN i = 0; i < n && !res; i++) {
        UINT8 *hp = 0;
        if (bs_handle(hb[i], &DEVICE_PATH_GUID, (void **)&hp) || !hp) continue;
        for (UINT8 *x = hp; !dp_end(x); x += dp_nlen(x)) {
            if (dp_nlen(x) < 4) break;
            if (x[0] == 4 && x[1] == 1 && dp_nlen(x) >= 42) {
                int same = 1;
                for (int b = 0; b < 16; b++) if (x[24 + b] != dp[24 + b]) same = 0;
                for (int b = 4; b < 8; b++) if (x[b] != dp[b]) same = 0;
                if (same) res = dp_join(hp, (UINTN)(x + dp_nlen(x) - hp), dp + dp_nlen(dp), rest);
                break;
            }
        }
    }
    pool_free(hb);
    return res;
}
static int has_file_node(const UINT8 *dp)
{
    for (; !dp_end(dp); dp += dp_nlen(dp)) { if (dp_nlen(dp) < 4) return 0; if (dp[0] == 4 && dp[1] == 4) return 1; }
    return 0;
}
/* a path that ends at a disk or volume: the first volume under it with \EFI\Boot\bootx64.efi */
static void *add_default_file(const UINT8 *dp)
{
    UINTN dl = dp_size(dp);
    for (int i = 0; i < NVol; i++) {
        UINT8 *vp = 0;
        if (bs_handle(Vol[i].h, &DEVICE_PATH_GUID, (void **)&vp) || !vp || dp_size(vp) < dl) continue;
        int same = 1;
        for (UINTN b = 0; b < dl; b++) if (vp[b] != dp[b]) { same = 0; break; }
        if (same && vol_has(Vol[i].h, L"\\EFI\\Boot\\bootx64.efi")) return dp_file(vp, L"\\EFI\\Boot\\bootx64.efi");
    }
    return 0;
}
/* does this full path start UWE itself? (same volume and same file) */
static int is_self(const UINT8 *dp)
{
    EFI_STATUS (*LocateDevicePath)(const EFI_GUID *, void **, EFI_HANDLE *) = BS->Fn[BS_LocateDevicePath];
    EFI_LOADED_IMAGE *li = 0;
    void *p = (void *)dp;
    EFI_HANDLE h = 0;
    CHAR16 f[260];
    UINTN n = 0;
    if (bs_handle(Image, &LOADED_IMAGE_GUID, (void **)&li) || !li) return 0;
    if (LocateDevicePath(&SFS_GUID, &p, &h) || h != li->DeviceHandle) return 0;
    for (UINT8 *x = p; !dp_end(x) && dp_nlen(x) >= 4; x += dp_nlen(x)) {
        if (x[0] == 4 && x[1] == 4) {
            CHAR16 *s = (CHAR16 *)(x + 4);
            for (UINTN i = 0; i < (dp_nlen(x) - 4) / 2 && s[i] && n < 258; i++) {
                if (n && f[n - 1] != '\\' && i == 0 && s[0] != '\\') f[n++] = '\\';
                f[n++] = s[i] == '/' ? '\\' : s[i];
            }
        }
    }
    f[n] = 0;
    return n && wieq(f, SelfPath);
}

typedef struct { void *dp; void *opt; UINT32 optLen; } BOOTENT;

/* 1 = something was picked (Choice filled), 0 = back */
static int other_device(void)
{
    static ITEM it[MAXITEMS];
    static BOOTENT be[MAXITEMS];
    static const CHAR16 *const keys[] = { L"Up/Down", L"Select", L"Enter", L"Boot", L"Esc", L"Back", 0 };
    UINTN osz = 0;
    UINT16 *order;
    int n = 0, sel = 0, nent = 0;

    scan_volumes();
    it[n].heading = 1; wcpy(it[n].text, 100, L"Firmware boot entries"); be[n].dp = 0; n++;
    order = get_var(L"BootOrder", &osz);
    for (UINTN i = 0; order && i < osz / 2 && n < MAXITEMS - 2; i++) {
        CHAR16 vn[16]; UINTN sz = 0; UINT8 *o, *dp, *full;
        wcpy(vn, 16, L"Boot"); wcat(vn, 16, hex4(order[i]));
        o = get_var(vn, &sz);
        if (!o || sz < 8) { pool_free(o); continue; }
        UINT32 attr = o[0] | (o[1] << 8) | ((UINT32)o[2] << 16) | ((UINT32)o[3] << 24);
        UINT16 fpl = (UINT16)(o[4] | (o[5] << 8));
        CHAR16 *desc = (CHAR16 *)(o + 6);
        UINTN dl = 0;
        while (6 + (dl + 1) * 2 <= sz && desc[dl]) dl++;
        if (!(attr & 1) || (attr & 8) || 6 + (dl + 1) * 2 + fpl > sz || fpl < 4) { pool_free(o); continue; }  /* inactive or hidden */
        dp = o + 6 + (dl + 1) * 2;
        full = dp;
        if (dp[0] == 4 && dp[1] == 1) { void *x = expand_hd(dp); if (x) full = x; }
        if (!has_file_node(full)) { void *x = add_default_file(full); if (x) full = x; }
        if (is_self(full)) { pool_free(o); continue; }                 /* UWE's own entry */
        it[n].heading = 0; it[n].dim = 0;
        wcpy(it[n].text, 100, L"Boot"); wcat(it[n].text, 100, hex4(order[i])); wcat(it[n].text, 100, L"  ");
        { UINTN m = wlen(it[n].text); for (UINTN c = 0; c < dl && m < 90; c++) it[n].text[m++] = desc[c]; it[n].text[m] = 0; }
        be[n].dp = full;
        be[n].opt = o + 6 + (dl + 1) * 2 + fpl;
        be[n].optLen = (UINT32)(sz - (6 + (dl + 1) * 2 + fpl));
        n++; nent++;
    }
    if (!nent) { it[n].heading = 1; wcpy(it[n].text, 100, L"  (none)"); n++; }
    it[n].heading = 1; wcpy(it[n].text, 100, L"Drives with \\EFI\\Boot\\bootx64.efi"); n++;
    {
        int nd = 0;
        for (int i = 0; i < NVol && n < MAXITEMS; i++) {
            void *vp = 0;
            if (!vol_has(Vol[i].h, L"\\EFI\\Boot\\bootx64.efi")) continue;
            if (Vol[i].self && wieq(SelfPath, L"\\EFI\\Boot\\bootx64.efi")) continue;   /* that's UWE */
            if (bs_handle(Vol[i].h, &DEVICE_PATH_GUID, &vp) || !vp) continue;
            it[n].heading = 0; it[n].dim = 0;
            wcpy(it[n].text, 100, Vol[i].name); pad(it[n].text, 100, 6); wcat(it[n].text, 100, Vol[i].desc);
            be[n].dp = dp_file(vp, L"\\EFI\\Boot\\bootx64.efi"); be[n].opt = 0; be[n].optLen = 0;
            n++; nd++;
        }
        if (!nd) { it[n].heading = 1; wcpy(it[n].text, 100, L"  (none)"); n++; }
    }
    for (;;) {
        LIST L = {0};
        int k;
        L.title = L"Boot Other Device"; L.it = it; L.n = n;
        L.l1 = L""; L.t1 = L"The patches apply to what you start - turn them off in Settings if needed"; L.a1 = C_GREY;
        L.keys = keys;
        k = list_run(&L, &sel);
        if (k == K_ESC || k == K_BACK) return 0;
        if (k != K_ENTER || sel < 0 || it[sel].heading || !be[sel].dp) continue;
        Choice.kind = 2;
        Choice.dp = be[sel].dp;
        Choice.opt = be[sel].opt; Choice.optLen = be[sel].optLen;
        wcpy(Choice.desc, LINELEN, it[sel].text);
        return 1;
    }
}

/* ---- Settings */

typedef struct { const char *key; int *v; int min, max; const CHAR16 *help; } SETTING;
static int ResIdx;          /* 0 = 1024x768, 1 = 800x600, 2 = the custom one from UWE.ini */
static UINT32 ResCustomW, ResCustomH;
static SETTING Set[] = {
    { "Verbose",       &Cfg.Verbose,       0, 3,  L"Boot screen: 0 title, 1 summary, 2 full log, 3 full log + key" },
    { "VerboseTime",   &Cfg.VerboseTime,   0, 30, L"Seconds the full log takes to scroll (Verbose 2 and 3)" },
    { "HeaderTime",    &Cfg.HeaderTime,    0, 30, L"Seconds the title stays before the rest appears" },
    { "LogFile",       &Cfg.LogFile,       0, 1,  L"Write UWE.log next to the loader" },
    { "Madt",          &Cfg.Madt,          0, 1,  L"Set the ACPI MADT PC-AT compatible flag (Windows 7's HAL needs it)" },
    { "Int10",         &Cfg.Int10,         0, 1,  L"VESA video BIOS for INT 10h (XP x64 / Vista / 7 need it)" },
    { "Int10Low",      &Cfg.Int10Low,      0, 1,  L"Video BIOS in low memory (0000:0500) - for XP x64 / Server 2003 x64" },
    { "GopWindow",     &Cfg.GopWindow,     0, 2,  L"0 off, 1 add the window, 2 the window replaces a real mode of that size" },
    { "Resolution",    &ResIdx,            0, 1,  L"Size of the window and of VESA mode 0x140" },
    { "PassOptions",   &Cfg.PassOptions,   0, 1,  L"Pass the firmware's boot options on to the boot manager" },
    { "BootMenu",      &Cfg.BootMenu,      0, 1,  L"Show this Main Menu at every start (Esc while UWE starts opens it too)" },
    { "BootMenuTimer", &Cfg.BootMenuTimer, 0, 60, L"Seconds before Continue Boot starts by itself - 0 = no timer" },
    { "ChainAsSelf",   &Cfg.ChainAsSelf,   0, 1,  L"Testing only: start the .bak under this file's name (0xc0000428)" },
    { "GopAllOutputs", &Cfg.GopAllOutputs, 0, 1,  L"Testing only: add the window to every graphics output" },
    { "GopStrictBlt",  &Cfg.GopStrictBlt,  0, 1,  L"Testing only: refuse drawing outside the window" },
};
#define NSET ((int)(sizeof(Set) / sizeof(Set[0])))

static void res_sync_in(void)       /* Cfg.ResW/H -> ResIdx */
{
    if (Cfg.ResW == 1024 && Cfg.ResH == 768) ResIdx = 0;
    else if (Cfg.ResW == 800 && Cfg.ResH == 600) ResIdx = 1;
    else { ResIdx = 2; ResCustomW = Cfg.ResW; ResCustomH = Cfg.ResH; }
    Set[8].max = ResCustomW ? 2 : 1;
}
static void res_sync_out(void)
{
    if (ResIdx == 0) { Cfg.ResW = 1024; Cfg.ResH = 768; }
    else if (ResIdx == 1) { Cfg.ResW = 800; Cfg.ResH = 600; }
    else { Cfg.ResW = ResCustomW; Cfg.ResH = ResCustomH; }
}
static void value_text(int i, CHAR16 *d, UINTN cap)
{
    int v = *Set[i].v;
    d[0] = 0;
    if (Set[i].v == &ResIdx) {
        UINT32 w = v == 0 ? 1024 : v == 1 ? 800 : ResCustomW, h = v == 0 ? 768 : v == 1 ? 600 : ResCustomH;
        dcat(d, cap, w); wcat(d, cap, L"x"); dcat(d, cap, h);
        return;
    }
    dcat(d, cap, (UINT64)v);
    if (Set[i].max == 1) wcat(d, cap, v ? L"  on" : L"  off");
    else if (Set[i].v == &Cfg.Verbose) wcat(d, cap, v == 0 ? L"  title" : v == 1 ? L"  summary" : v == 2 ? L"  full log" : L"  full log + key");
    else if (Set[i].v == &Cfg.GopWindow) wcat(d, cap, v == 0 ? L"  off" : v == 1 ? L"  add" : L"  replace");
    else if (Set[i].v == &Cfg.BootMenuTimer) wcat(d, cap, v ? L" s" : L"  no timer");
    else wcat(d, cap, L" s");
}

/* writes the settings into UWE.ini: changes the value of existing lines (comments
 * stay), appends settings that are missing and not at their default. 1 = ok */
static int save_ini(void)
{
    static char outb[20000];
    UINTN len = 0, o = 0;
    char *t = read_file(in_dir(L"UWE.ini"), &len);
    int done[NSET];
    EFI_FILE *f = 0;
    for (int i = 0; i < NSET; i++) done[i] = 0;
    for (UINTN i = 0; t && i < len; ) {
        UINTN s = i, e, ks;
        while (i < len && t[i] != '\n') i++;
        e = i < len ? i + 1 : i;                    /* include the \n */
        i = e;
        ks = s;
        while (ks < e && (t[ks] == ' ' || t[ks] == '\t')) ks++;
        int hit = -1;
        if (ks < e && t[ks] != ';' && t[ks] != '#' && t[ks] != '[') {
            UINTN ke = ks;
            while (ke < e && t[ke] != '=' && t[ke] != ' ' && t[ke] != '\t') ke++;
            UINTN eq = ke;
            while (eq < e && (t[eq] == ' ' || t[eq] == '\t')) eq++;
            if (eq < e && t[eq] == '=') {
                for (int k = 0; k < NSET; k++) if (key_is(t + ks, ke - ks, Set[k].key)) { hit = k; break; }
                if (key_is(t + ks, ke - ks, "Gop1024")) hit = 7;
            }
            if (hit >= 0) {
                CHAR16 v[24];
                UINTN le = e;                           /* keep the line's own ending */
                while (le > s && (t[le - 1] == '\n' || t[le - 1] == '\r')) le--;
                for (UINTN c = s; c <= eq && o < sizeof(outb) - 64; c++) outb[o++] = t[c];
                if (Set[hit].v == &ResIdx) { v[0] = 0; value_text(hit, v, 24); }
                else { v[0] = 0; dcat(v, 24, (UINT64)*Set[hit].v); }
                for (CHAR16 *c = v; *c && o < sizeof(outb) - 64; c++) outb[o++] = (char)*c;
                for (UINTN c = le; c < e && o < sizeof(outb) - 64; c++) outb[o++] = t[c];
                done[hit] = 1;
                continue;
            }
        }
        for (UINTN c = s; c < e && o < sizeof(outb) - 64; c++) outb[o++] = t[c];
    }
    {
        static const int def[NSET] = { 0, 4, 2, 1, 1, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0 };
        int first = 1;
        for (int k = 0; k < NSET; k++) {
            if (done[k] || *Set[k].v == def[k]) continue;
            if (first) {
                if (o && outb[o - 1] != '\n') { outb[o++] = '\r'; outb[o++] = '\n'; }
                const char *h = "\r\n; added by the UWE Main Menu\r\n";
                while (*h && o < sizeof(outb) - 64) outb[o++] = *h++;
                first = 0;
            }
            CHAR16 v[24]; v[0] = 0;
            if (Set[k].v == &ResIdx) value_text(k, v, 24); else dcat(v, 24, (UINT64)*Set[k].v);
            for (const char *c = Set[k].key; *c && o < sizeof(outb) - 64; c++) outb[o++] = *c;
            outb[o++] = '=';
            for (CHAR16 *c = v; *c && o < sizeof(outb) - 64; c++) outb[o++] = (char)*c;
            outb[o++] = '\r'; outb[o++] = '\n';
        }
    }
    if (t) pool_free(t);
    if (!Root || Root->Open(Root, &f, in_dir(L"UWE.ini"), FILE_READ | FILE_WRITE | FILE_CREATE, 0)) return 0;
    {
        UINTN n = o;
        EFI_STATUS st = f->SetPosition(f, 0);
        if (!st) st = f->Write(f, &n, outb);
        if (!st && n == o && o < len) {
            /* shorter than before: cut the file, or blank out the old tail */
            UINT64 ib[80];
            UINTN isz = sizeof(ib);
            EFI_FILE_INFO *fi = (EFI_FILE_INFO *)ib;
            int cut = 0;
            if (f->GetInfo && !f->GetInfo(f, (EFI_GUID *)&FILE_INFO_GUID, &isz, fi)) {
                fi->FileSize = o;
                cut = f->SetInfo && !f->SetInfo(f, (EFI_GUID *)&FILE_INFO_GUID, isz, fi);
            }
            if (!cut) {
                static char sp[512];
                for (UINTN i = 0; i < sizeof(sp); i++) sp[i] = ' ';
                for (UINTN left = len - o; left && !st; ) { UINTN m = left > sizeof(sp) ? sizeof(sp) : left; n = m; st = f->Write(f, &n, sp); left -= m; }
            }
        }
        if (f->Flush) f->Flush(f);
        f->Close(f);
        return !st;
    }
}

static void settings(void)
{
    static ITEM it[MAXITEMS];
    static const CHAR16 *help[MAXITEMS];
    static const CHAR16 *const keys[] = { L"Up/Down", L"Select", L"Left/Right", L"Change", L"Enter", L"Next value / Choose", L"Esc", L"Back", 0 };
    int saved[NSET], sel = 0;
    const CHAR16 *status = L""; UINTN sattr = C_GREY;
    CHAR16 stat[LINELEN];
    UINT32 sw = Cfg.ResW, sh = Cfg.ResH;
    res_sync_in();
    for (int i = 0; i < NSET; i++) saved[i] = *Set[i].v;
    for (;;) {
        LIST L = {0};
        int n = 0, k;
        for (int i = 0; i < NSET; i++, n++) {
            CHAR16 v[40];
            it[n].heading = 0; it[n].dim = 0;
            { UINTN m = 0; const char *c = Set[i].key; while (*c && m < 98) it[n].text[m++] = (CHAR16)*c++; it[n].text[m] = 0; }
            pad(it[n].text, 100, 16);
            value_text(i, v, 40); wcat(it[n].text, 100, v);
            if (*Set[i].v != saved[i]) { pad(it[n].text, 100, 36); wcat(it[n].text, 100, L"*"); }
            help[n] = Set[i].help;
        }
        it[n].heading = 1; it[n].text[0] = 0; help[n] = 0; n++;
        int aUse = n, aSave = n + 1, aDiscard = n + 2;
        it[n].heading = 0; it[n].dim = 0; wcpy(it[n].text, 100, L"Use for this boot");  help[n] = L"Back to the Main Menu with these settings (UWE.ini is not changed)"; n++;
        it[n].heading = 0; it[n].dim = 0; wcpy(it[n].text, 100, L"Save to UWE.ini");    help[n] = L"Write the settings into UWE.ini - comments and other lines are kept"; n++;
        it[n].heading = 0; it[n].dim = 0; wcpy(it[n].text, 100, L"Discard changes");    help[n] = L"Back to the Main Menu with the settings UWE started with"; n++;
        L.title = L"Settings"; L.it = it; L.n = n; L.help = help;
        L.l2 = L""; L.t2 = status; L.a2 = sattr;
        L.keys = keys;
        k = list_run(&L, &sel);
        status = L""; sattr = C_GREY;
        if (k == K_ESC || k == K_BACK || (k == K_ENTER && sel == aUse)) { res_sync_out(); return; }
        if (k == K_ENTER && sel == aDiscard) {
            for (int i = 0; i < NSET; i++) *Set[i].v = saved[i];
            Cfg.ResW = sw; Cfg.ResH = sh;
            return;
        }
        if (k == K_ENTER && sel == aSave) {
            res_sync_out();
            wcpy(stat, LINELEN, L"[SUCCESS] Saved to "); wcat(stat, LINELEN, in_dir(L"UWE.ini"));
            if (save_ini()) { for (int i = 0; i < NSET; i++) saved[i] = *Set[i].v; status = stat; sattr = C_GREEN; IniFound = 1; }
            else { status = L"[FAIL] Could not write UWE.ini (read-only volume?) - the settings still apply to this boot"; sattr = C_RED; }
            continue;
        }
        if (sel < NSET && (k == K_LEFT || k == K_RIGHT || k == K_ENTER)) {
            int *v = Set[sel].v;
            if (k == K_LEFT) *v = *v > Set[sel].min ? *v - 1 : Set[sel].max;
            else *v = *v < Set[sel].max ? *v + 1 : Set[sel].min;
            res_sync_out();
        }
    }
}

/* ---- the Main Menu */

enum { M_CONTINUE, M_CUSTOM, M_SETTINGS, M_OTHER, M_EXIT };

static void patches_text(CHAR16 *d, UINTN cap)
{
    int p = 0;
    d[0] = 0;
    if (Cfg.Madt) { wcat(d, cap, L"MADT PC-AT"); p++; }
    if (Cfg.GopWindow) {
        if (p++) wcat(d, cap, L" | ");
        wcat(d, cap, L"GOP "); dcat(d, cap, Cfg.ResW); wcat(d, cap, L"x"); dcat(d, cap, Cfg.ResH);
        wcat(d, cap, Cfg.GopWindow == 2 ? L" window (replace)" : L" window");
    }
    if (Cfg.Int10) { if (p++) wcat(d, cap, L" | "); wcat(d, cap, Cfg.Int10Low ? L"Int10h video (low memory)" : L"Int10h video"); }
    if (!p) wcat(d, cap, L"none");
}

static int main_menu(int haveTarget)
{
    static ITEM it[5];
    static const CHAR16 *const names[5] = { L"Continue Boot", L"Custom Boot Manager Path", L"Settings", L"Boot Other Device", L"Exit" };
    static const CHAR16 *const keys[] = { L"Up/Down", L"Select", L"Enter", L"Choose", L"Esc", L"Continue Boot", 0 };
    static int sel = 0, first = 1;
    CHAR16 bm[LINELEN], pt[LINELEN];
    LIST L = {0};
    int k;
    for (int i = 0; i < 5; i++) { it[i].heading = 0; it[i].dim = 0; wcpy(it[i].text, 100, names[i]); }
    if (haveTarget) wcpy(bm, LINELEN, TargetPath);
    else { wcpy(bm, LINELEN, Wanted[0] ? Wanted : L"<name>.bak"); wcat(bm, LINELEN, L" not found in "); wcat(bm, LINELEN, SelfDir); }
    patches_text(pt, LINELEN);
    L.title = L"Main Menu"; L.it = it; L.n = 5;
    L.l1 = L"Boot manager"; L.t1 = bm; L.a1 = haveTarget ? C_GREY : C_RED;
    L.l2 = L"Patches"; L.t2 = pt; L.a2 = C_GREY;
    L.keys = keys;
    L.timeout = first && Cfg.BootMenuTimer > 0 ? (UINTN)Cfg.BootMenuTimer : 0;
    first = 0;
    k = list_run(&L, &sel);
    if (k == K_TIMEOUT || k == K_ESC) return M_CONTINUE;
    if (k != K_ENTER) return -1;
    return sel;
}

/* Esc pressed (or held) while UWE starts */
static int esc_pressed(void)
{
    EFI_INPUT_KEY k;
    int esc = 0;
    for (int i = 0; i < 32; i++) {
        int r = read_key(&k);
        if (r == K_NONE) break;
        if (r == K_ESC) esc = 1;
    }
    return esc;
}

/* 1 = boot (Choice says what), 0 = Exit */
static int run_menu(int haveTarget)
{
    EFI_STATUS (*SetWatchdogTimer)(UINTN, UINT64, UINTN, CHAR16 *) = BS->Fn[BS_SetWatchdogTimer];
    SetWatchdogTimer(0, 0, 0, 0);                   /* no firmware reset while the menu waits */
    MenuShown = 1;
    scr_init();
    ST->ConOut->EnableCursor(ST->ConOut, 0);
    for (;;) {
        switch (main_menu(haveTarget)) {
        case M_CONTINUE: Choice.kind = 0; return 1;
        case M_CUSTOM:   if (browse()) return 1; break;
        case M_SETTINGS: settings(); break;
        case M_OTHER:    if (other_device()) return 1; break;
        case M_EXIT:     return 0;
        }
    }
}

/* starts a file on any volume (kind 1) */
static EFI_STATUS chain_on(EFI_HANDLE dev, const CHAR16 *path, EFI_HANDLE *child)
{
    EFI_STATUS (*LoadImage)(UINT8, EFI_HANDLE, void *, void *, UINTN, EFI_HANDLE *) = BS->Fn[BS_LoadImage];
    void *vp = 0, *dp;
    EFI_STATUS st;
    *child = 0;
    if ((st = bs_handle(dev, &DEVICE_PATH_GUID, &vp))) return st;
    if (!(dp = dp_file(vp, path))) return EFIERR(9);
    st = LoadImage(0, Image, dp, 0, 0, child);
    pool_free(dp);
    return st;
}
/* starts a firmware boot entry's device path (kind 2) */
static EFI_STATUS chain_dp(void *dp, EFI_HANDLE *child)
{
    EFI_STATUS (*LoadImage)(UINT8, EFI_HANDLE, void *, void *, UINTN, EFI_HANDLE *) = BS->Fn[BS_LoadImage];
    *child = 0;
    return LoadImage(1, Image, dp, 0, 0, child);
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

    /* 2.0: the Main Menu comes before any patch. It opens with BootMenu=1, with
     * Esc pressed while UWE starts, or when there is no boot manager to start */
    if (Cfg.BootMenu || esc_pressed() || !haveTarget) {
        if (!run_menu(haveTarget)) {                    /* Exit: back to the firmware, nothing changed */
            colour(C_GREY);
            ST->ConOut->ClearScreen(ST->ConOut);
            if (Root) { Root->Close(Root); Root = 0; }
            return EFI_SUCCESS;
        }
        colour(C_GREY);
        ST->ConOut->ClearScreen(ST->ConOut);
    }
    if (Choice.kind) haveTarget = 1;                    /* something else was picked */

    /* log: title, underline, description, settings, then the work */
    l = line(C_WHITE, 0); l->header = 1; wcat(l->text, LINELEN, UWE_TITLE);
    l = line(C_WHITE, 0); l->header = 1;
    for (UINTN i = 0; i < wlen(UWE_TITLE) && i + 1 < LINELEN; i++) l->text[i] = '=';
    l = line(C_GREY, 0); wcat(l->text, LINELEN, UWE_DESC);
    {
        UINTN bodyStart = NLines;
        if (Choice.kind) {
            l = SUCCESS(); wcat(l->text, LINELEN, IniFound ? L"UWE.ini - Settings Loaded" : L"UWE.ini not found, default settings");
        } else if (haveTarget && IniFound) {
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
        if (Cfg.BootMenu) { wcat(l->text, LINELEN, L" BootMenu=1 BootMenuTimer="); dcat(l->text, LINELEN, Cfg.BootMenuTimer); }
        if (!Cfg.PassOptions) wcat(l->text, LINELEN, L" PassOptions=0");
        if (IniBad) { wcat(l->text, LINELEN, L" ("); dcat(l->text, LINELEN, IniBad); wcat(l->text, LINELEN, L" unknown or bad lines ignored)"); }
        if (MenuShown) {
            l = ACTION(); wcat(l->text, LINELEN, L"Main Menu: ");
            if (Choice.kind == 1) { wcat(l->text, LINELEN, L"Custom Boot Manager Path "); wcat(l->text, LINELEN, Choice.desc); }
            else if (Choice.kind == 2) { wcat(l->text, LINELEN, L"Boot Other Device - "); wcat(l->text, LINELEN, Choice.desc); }
            else wcat(l->text, LINELEN, L"Continue Boot");
        }

        /* work */
        if (Cfg.Madt) do_madt();
        else { blank(); wcat(INFO()->text, LINELEN, L"MADT patch off (Madt=0)"); }
        do_gop();
        do_int10();

        blank();
        if (haveTarget) {
            void *src = 0;
            UINTN srcSize = 0;
            if (Cfg.ChainAsSelf && !Choice.kind) {
                src = read_whole(TargetPath, &srcSize);
                if (!src) wcat(FAIL()->text, LINELEN, L"ChainAsSelf: could not read the .bak - loading it by its own name");
            }
            if (Choice.kind == 1)      r = chain_on(Choice.dev, Choice.path, &child);
            else if (Choice.kind == 2) r = chain_dp(Choice.dp, &child);
            else                       r = chain(src ? SelfPath : TargetPath, src, srcSize, &child);
            if (src) pool_free(src);
            if (r) {
                l = FAIL(); wcat(l->text, LINELEN, L"Could not load "); wcat(l->text, LINELEN, Choice.kind ? Choice.desc : TargetPath);
                wcat(l->text, LINELEN, L" ("); hcat(l->text, LINELEN, r); wcat(l->text, LINELEN, L")");
            } else {
                EFI_LOADED_IMAGE *mine = 0, *its = 0;
                l = ACTION(); wcat(l->text, LINELEN, L"Loaded "); wcat(l->text, LINELEN, Choice.kind ? Choice.desc : TargetPath);
                if (src) { wcat(l->text, LINELEN, L" as "); wcat(l->text, LINELEN, SelfName); }
                /* a firmware boot entry gets its own load options, like the firmware would give it */
                if (Choice.kind == 2 && Choice.optLen && !bs_handle(child, &LOADED_IMAGE_GUID, (void **)&its) && its) {
                    its->LoadOptions = Choice.opt;
                    its->LoadOptionsSize = Choice.optLen;
                    l = logonly(); wcat(l->text, LINELEN, L"Boot entry's load options passed on: ");
                    dcat(l->text, LINELEN, Choice.optLen); wcat(l->text, LINELEN, L" bytes");
                }
                /* UWE's own options only go to a Windows boot manager (a .bak or bootmgfw.efi) */
                if (Choice.kind == 1 && !ends_with(Choice.path, L".bak") && !ends_with(Choice.path, L"\\bootmgfw.efi")) its = 0;
                else if (Choice.kind == 2) its = 0;
                else if (Cfg.PassOptions && !bs_handle(Image, &LOADED_IMAGE_GUID, (void **)&mine) && mine &&
                    !bs_handle(child, &LOADED_IMAGE_GUID, (void **)&its) && its) {
                    its->LoadOptions = mine->LoadOptions;
                    its->LoadOptionsSize = mine->LoadOptionsSize;
                    l = logonly(); wcat(l->text, LINELEN, L"Load options passed on: ");
                    dcat(l->text, LINELEN, mine->LoadOptionsSize); wcat(l->text, LINELEN, L" bytes");
                    if (mine->LoadOptionsSize >= 7 && mine->LoadOptions && sig_eq(mine->LoadOptions, "WINDOWS"))
                        wcat(l->text, LINELEN, L" (Windows Boot Manager entry)");
                }
                l = SUCCESS();
                if (Choice.kind) { wcat(l->text, LINELEN, L"Starting "); wcat(l->text, LINELEN, Choice.desc); }
                else wcat(l->text, LINELEN, L"Starting Windows Boot Manager");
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
        if (!MenuShown) stall_us((UINTN)Cfg.HeaderTime * 1000000);   /* the menu already showed the title */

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
