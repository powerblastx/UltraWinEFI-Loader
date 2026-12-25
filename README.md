<img width="1800" height="254" alt="UWE-Logo" src="https://github.com/user-attachments/assets/757168b6-eed5-4004-b28f-9e3e061beea1" />

# A UEFI boot loader for legacy Windows


UltraWinEFI Loader lets Windows XP, Vista, and 7 x64 boot on modern PCs (UEFI Class 3, no CSM / legacy BIOS). It runs before the Windows Boot Manager, fixes the things these older Windows versions expect from a PC, and then starts the Boot Manager that's already on the disk.

On a UEFI-only PC, stock Windows 7 either stops with a 0x79 MISMATCHED_HAL blue screen or hangs at "Starting Windows", because there's no video BIOS (INT 10h) and the ACPI tables don't say the PC is PC-AT compatible. Windows XP, Vista. and 7 also only use graphics in the boot menu and boot screen at 1024x768 or 800x600, which most laptop screens don't offer. UltraWinEFI Loader fixes all three in memory, every boot, without changing any Windows files or the BCD.

NOTE: Use at your own risk and keep a backup of your EFI partition. Secure Boot must be turned off.

<img width="638" height="91" alt="image" src="https://github.com/user-attachments/assets/9227494c-a8b2-4adc-90be-91af4bd15ffa" />


## How It Works:

The loader is installed in place of the boot manager file the firmware starts (`bootmgfw.efi` or `bootx64.efi`). The original file is kept next to it as `.bak`. On every boot the loader:

1. Reads its settings from `UWE.ini` in its own folder.
2. **MADT fix** - sets the "PC-AT compatible" flag in the ACPI MADT table and fixes its checksum. Without it, Windows's HAL stops with 0x79 MISMATCHED_HAL.
3. **GOP window** - adds one extra graphics mode (1024x768 by default) to the firmware's screen, shown as a window in the middle of the native screen. It's only added to the list: Windows picks it by itself when it wants graphics for the boot menu, the F8 menu and the Windows 7 boot animation. With GopWindow=2, a real mode of the same size is replaced by the window instead, so the screen never leaves its native resolution.
4. **INT 10h video BIOS** - builds a small VESA 3.0 video BIOS at C000:0000 and points the INT 10h vector to it. Vista and 7 need it to get past "Starting Windows" and for the standard VGA driver. It offers the window mode and the full screen size, with the screen's real line length. With Int10Low=1 it's built at 0000:0500 instead, for Windows XP x64.
5. Starts `<its own name>.bak` (for custom setups), or else `bootmgfw.bak` / `bootx64.bak`, and passes on the firmware's boot options, the same as a direct boot.

Every step is logged to `UWE.log` next to the loader. Each step can be switched off in `UWE.ini`.

## Prerequisites:

- A 64-bit UEFI PC with Secure Boot turned off
- Windows XP, Vista, or 7 x64
- Access to the EFI partition: Windows as administrator, or Windows PE / Windows Setup (Shift+F10)
- Optional, for the XP / Vista / 7 boot animation, text screens and readable blue screens: [Vista-UEFI-Boot-Animation-Patcher](https://github.com/powerblastx/Vista-UEFI-Boot-Animation-Patcher)
- For XP x64: set up to boot through a Vista-based winload with its own BCD entry, and XP's boot video driver patched for UEFI.
## Install Steps (Installer Script):

1. Download the release and unzip it. Keep `UWELoader.efi`, `UWE.ini` and `Install-UWE.cmd` together.
2. Run `Install-UWE.cmd` as administrator, or from a Command Prompt in Windows PE / Setup.
3. Choose **1 - Install or update**.
4. Choose the EFI partition:
   - **This PC's EFI partition** - mounts it for you (in Windows only)
   - **A drive that already has a letter** - a USB stick, or a partition you gave a letter
   - **Show all volumes** - lists every volume with diskpart; pick the EFI partition (a small FAT32 volume) and it gets a letter for you
5. Choose where to install:
   - `\EFI\Microsoft\Boot\bootmgfw.efi` - the "Windows Boot Manager" entry in the firmware
   - `\EFI\Boot\bootx64.efi` - the fallback a PC uses when you boot the disk or USB stick itself
   - or both
6. Check the summary and type `Y` to start. `N` cancels without changing anything.

The installer renames the boot manager to `.bak`, copies the loader in its place and creates `UWE.ini`. Running it again updates the loader and keeps your settings. If the file there is a new Windows boot manager (after Windows Setup or an update put one back), that one becomes the new `.bak`.

The installer only uses commands built into Windows, so it also works in the Windows 7 Setup / PE command prompt.

## Install Steps (Installer Script):
 
1. Download the release and unzip it. Keep `UWELoader.efi`, `UWE.ini` and `Install-UWE.cmd` together.
2. Run `Install-UWE.cmd` as administrator, or from a Command Prompt in Windows PE / Setup.
3. Choose **1 - Install or update**.
4. Choose the EFI partition:
   - **This PC's EFI partition** - mounts it for you (in Windows only)
   - **A drive that already has a letter** - a USB stick, or a partition you gave a letter
   - **Show all volumes** - lists every volume with diskpart; pick the EFI partition (a small FAT32 volume) and it gets a letter for you
5. Choose where to install:
   - `\EFI\Microsoft\Boot\bootmgfw.efi` - the "Windows Boot Manager" entry in the firmware
   - `\EFI\Boot\bootx64.efi` - the fallback a PC uses when you boot the disk or USB stick itself
   - or both
6. Check the summary and type `Y` to start. `N` cancels without changing anything.
 
The installer renames the boot manager to `.bak`, copies the loader in its place and creates `UWE.ini`. Running it again updates the loader and keeps your settings. When updating from 1.0, your `UWE.ini` is kept as it is: settings it doesn't have yet (`Int10Low`, `GopWindow=2`) use their defaults, so add them by hand if you need them. If the file there is a new Windows boot manager (after Windows Setup or an update put one back), that one becomes the new `.bak`.
 
The installer only uses commands built into Windows, so it also works in the Windows 7 Setup / PE command prompt.
 
## Install Steps (Manual):
 
On the EFI partition (here `S:`), for the Windows Boot Manager entry:
 
```
ren S:\EFI\Microsoft\Boot\bootmgfw.efi bootmgfw.bak
copy UWELoader.efi S:\EFI\Microsoft\Boot\bootmgfw.efi
copy UWE.ini S:\EFI\Microsoft\Boot\UWE.ini
```
 
For a USB stick or the fallback path, do the same in `S:\EFI\Boot` with `bootx64.efi` / `bootx64.bak`.
 
## Settings (UWE.ini):
 
`UWE.ini` sits next to the loader. A missing `UWE.ini` means the defaults below.
 
- `Verbose` - what the boot screen shows (default 0):
  - `0` - title only, then `[SUCCESS] Settings Loaded - Starting OS`
  - `1` - title and description, then a one-line summary like `[SUCCESS] MADT patched | GOP 1024x768 window | Int10h video - Starting OS`
  - `2` - the full log scrolls by, then Windows starts
  - `3` - the full log, then "Press any key to continue"
- `VerboseTime` - seconds the full log takes to scroll (default 4)
- `HeaderTime` - seconds the title stays before the rest appears (default 2)
- `LogFile` - `1` writes `UWE.log` next to the loader (default 1)
- `Madt` - `1` applies the MADT PC-AT fix (default 1)
- `Int10` - `1` installs the INT 10h / VESA video BIOS (default 1)
- `Int10Low` - `1` builds the video BIOS in low memory (0000:0500) instead of C000:0000. Needed for Windows XP x64 / Server 2003 x64; leave it at 0 for Vista / 7 (default 0)
- `GopWindow` - the window graphics mode (default 1):
  - `0` - off
  - `1` - adds the window, only if the screen has no real mode of that size
  - `2` - if the screen has a real mode of that size, the window takes its place and the screen stays at its native resolution
- `Resolution` - size of the window, e.g. `1024x768` or `800x600` (default 1024x768). If the screen already has a real mode of that size, `GopWindow=1` uses that one and `GopWindow=2` replaces it with the window.
- `PassOptions` - `1` passes the firmware's boot options on to the Windows Boot Manager (default 1)
- `ChainAsSelf` - `1` starts the `.bak` under the loader's own name (default 0). Only for testing: a Microsoft-signed boot manager then fails its own signature check with 0xc0000428.
- `GopAllOutputs`, `GopStrictBlt` - older window behaviour, for testing only (default 0)

## Windows XP x64:
 
Once XP x64 boots through its Vista-based winload, these options may need to be set in `UWE.ini`:
 
```
Int10=1
Int10Low=1
GopWindow=2
Resolution=1024x768
```


## Multi-boot and Boot Managers:
 
- Booting Windows 8+ may fail with 0xc000000e
- If Vista only boots through an older boot manager on your PC, use two firmware boot entries: one for Windows 10 / 11 straight to their own boot manager, and one through UltraWinEFI for Vista / 7. Pick with the firmware's boot menu (F12 on most PCs).
- Windows 8 and later show a graphical boot menu. When you pick an older Windows there, the PC restarts before starting it. `bcdedit /set {bootmgr} bootmenupolicy legacy` switches to the old text menu, which starts it directly.
- Windows Setup and some updates put a fresh boot manager back. Run `Install-UWE.cmd` again afterwards: it puts the loader back in front and keeps the new boot manager as `.bak`.

## Uninstall:

Run `Install-UWE.cmd`, choose **2 - Uninstall**, pick the partition and path, and confirm with `Y`. It puts the `.bak` back as the original file. Or by hand:

```
del S:\EFI\Microsoft\Boot\bootmgfw.efi
ren S:\EFI\Microsoft\Boot\bootmgfw.bak bootmgfw.efi
```

## Troubleshooting:
 
- **Settings seem to be ignored** - the loader reads the `UWE.ini` in its own folder. The boot screen says which file it found (`bootmgfw.bak` = `\EFI\Microsoft\Boot`, `bootx64.bak` = `\EFI\Boot`). Edit that one. `UWE.log` is written there too.
- **`[FAIL] No boot manager to start`** - the `.bak` file is missing. Put a Windows boot manager there as `bootmgfw.bak` / `bootx64.bak`.
- **Boot menu or F8 menu stays black** - set `GopWindow=0`.
- **Black screen and the PC turns off after picking Windows** - Windows crashed before it could show anything. Try another boot manager as `.bak`, then `GopWindow=0`, then `Int10=0`, and check `UWE.log`.
- **0xc0000428 from the Windows Boot Manager** - set `ChainAsSelf=0`.
- **XP x64: STOP 0x50 PAGE_FAULT_IN_NONPAGED_AREA at `FFFFF800000C0700`** - set `Int10Low=1`.
- **XP x64: the desktop shows several striped copies of the screen** - set `GopWindow=2`, and set XP's resolution to the screen's native size.
- **0xc000000e when starting Windows 8 / 10 / 11** - the `.bak` is an older boot manager. See Multi-boot above.


## Credits & Compatibility:

Developed with the assistance of Claude AI. Not guaranteed to work on all hardware configurations

Thanks! - PBX Software - [www.powerblastx.com/software](https://www.powerblastx.com/software)

<img width="320" height="136" alt="image" src="https://github.com/user-attachments/assets/a0798371-4c16-492c-b47d-6a5a4b43c2a3" />

