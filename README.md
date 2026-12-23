# MinimalBoot v0.1 - safe UEFI GUI prototype

Native x86-64 UEFI graphical selection prototype for Linux Mint / Windows 8.1.

**Demo only.** It does not boot either OS, change firmware boot order, write to disks, or alter EFI files. The selection is visual only.

## Build on Linux Mint

```bash
sudo apt update
sudo apt install build-essential binutils gnu-efi
make
```

This produces `MinimalBoot.efi` (if GNU-EFI is installed in a standard package location).

## Test on your machine safely

You can run the app from a spare FAT32 USB drive without installing it or changing your normal boot entry:

1. Copy `MinimalBoot.efi` to `EFI/MinimalBoot/MinimalBoot.efi` on the USB drive. Do not format a drive for this test or overwrite any existing EFI files.
2. Reboot and open your firmware's one-time boot menu. Choose the USB drive, then launch that file using the firmware's **Boot from EFI file** option or an EFI shell (`fs0:\EFI\MinimalBoot\MinimalBoot.efi`; the USB may have a different `fsN:` mapping).
3. Use the controls below, then remove the USB drive after returning to firmware.

Do not change boot order, add a permanent boot entry, or modify your system EFI partition. If Secure Boot rejects the unsigned demo, leave Secure Boot enabled and use a disposable UEFI VM instead.

## Controls

- Left/right arrows: change selection and pause countdown
- Enter: confirm demo selection
- Escape: pause countdown
- Timeout: chooses Linux Mint *in demo mode*, then exits

## What is implemented

- Dark charcoal UEFI GOP canvas with a subtle gradient
- Rounded OS cards, abstract Mint/Windows symbols, bitmap labels and selection highlight
- Selection dots, countdown text and keyboard input
- Demo-only text confirmation after selection

## Not yet implemented

- Exact OS logos, mouse support
- Boot entry discovery and chainloading
- Secure Boot signing and real-hardware validation

## Safety

This is untested on physical hardware and may not render correctly on every firmware. The current build does not launch Mint or Windows. Keep existing bootloaders untouched. Secure Boot may refuse unsigned binaries.

## References

- GNU-EFI: https://wiki.osdev.org/GNU-EFI
- UEFI specification: https://uefi.org/specs/UEFI/2.10/index.html
