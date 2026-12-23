# MinimalBoot

MinimalBoot is an x86-64 UEFI graphical selector for Linux Mint and Windows 8.1. It renders a dark, rounded-card interface and can chainload the operating-system EFI files from a filesystem visible to firmware:

- Linux Mint: `\EFI\ubuntu\shimx64.efi`
- Windows 8.1: `\EFI\Microsoft\Boot\bootmgfw.efi`

The Mint entry starts Ubuntu's signed shim, which then continues through the installed GRUB configuration. MinimalBoot does not edit boot entries, boot order, disks, or EFI files.

## Build on Linux Mint

```bash
sudo apt update
sudo apt install build-essential binutils gnu-efi
make
```

This produces `MinimalBoot.efi` (with GNU-EFI installed in a standard package location).

## Test safely

The current build is unsigned. Secure Boot will normally reject it when launched directly, so do not disable Secure Boot to test it. Use a disposable UEFI VM with copied EFI files and no physical disks attached. Secure Boot signing and the optional GRUB integration are not implemented yet.

Do not install this build as the machine's default bootloader or overwrite an existing EFI file. If you later test on hardware, use a one-time boot method and a backup of the existing EFI files.

## Controls

- Left/right arrows: change the selected OS and pause the countdown
- Enter: start the selected OS
- Escape: pause the countdown and reset it to 10 seconds
- Countdown: automatically attempts the selected OS after 10 seconds

If a loader is missing or cannot be started, the selector stays open and displays an error.

## Current implementation

- GOP framebuffer UI with rounded OS cards, icons, labels, selection dots, and a 10-second countdown
- Discovery of Simple File System handles and UEFI `LoadImage` / `StartImage` chainloading for the two paths above
- No writes to disks, EFI files, UEFI variables, or boot order
- No Secure Boot signing, MOK enrollment, GRUB integration, or physical-hardware validation yet

## References

- GNU-EFI: https://wiki.osdev.org/GNU-EFI
- UEFI specification: https://uefi.org/specs/UEFI/2.10/index.html
