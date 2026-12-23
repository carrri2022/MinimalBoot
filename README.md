# MinimalBoot v0.1 - safe UEFI GUI prototype

Native x86-64 UEFI graphical selection prototype for Linux Mint / Windows 8.1.

**Demo only.** It does not boot either OS, change firmware boot order, write to disks, or alter EFI files.

## Build on Linux Mint

```bash
sudo apt update
sudo apt install build-essential binutils gnu-efi
make
```

This produces `MinimalBoot.efi` (if GNU-EFI is installed in a standard package location).

## Test safely

Use a disposable UEFI VM with OVMF/QEMU or a removable FAT32 USB drive's EFI shell. Launch `MinimalBoot.efi` from the EFI shell. **Do not set it as your default boot entry.** Do not overwrite existing EFI loaders.

## Controls

- Left/right arrows: change selection and pause countdown
- Enter: confirm demo selection
- Escape: pause countdown
- Timeout: chooses Linux Mint *in demo mode*, then exits

## What is implemented

- Dark charcoal full-screen UEFI GOP canvas
- Two selection cards with abstract Mint/Windows color symbols
- Selected-card border
- Countdown progress bar, timer and keyboard input
- Text confirmation after selection

## Not yet implemented

- Polished bitmap fonts, exact logos, rounded corners, gradients, mouse support
- Boot entry discovery and chainloading
- Secure Boot signing and real-hardware validation

## Safety

This is untested on physical hardware and may not render correctly on every firmware. Keep existing bootloaders untouched. Secure Boot may refuse unsigned binaries. Only add OS launching after verifying exact EFI device paths and a recovery plan.

## References

- GNU-EFI: https://wiki.osdev.org/GNU-EFI
- UEFI specification: https://uefi.org/specs/UEFI/2.10/index.html
