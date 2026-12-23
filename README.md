# MinimalBoot

MinimalBoot is an x86-64 UEFI graphical selector for Linux Mint and Windows 8.1. It renders a dark, rounded-card interface and can chainload the operating-system EFI files from a filesystem visible to firmware:

- Linux Mint: `\EFI\ubuntu\shimx64.efi`
- Windows 8.1: `\EFI\Microsoft\Boot\bootmgfw.efi`

The Mint entry starts Ubuntu's signed shim, which then continues through the installed GRUB configuration. MinimalBoot itself does not write disks or firmware variables.

## Build on Linux Mint

```bash
sudo apt update
sudo apt install build-essential binutils gnu-efi
make
```

This produces `MinimalBoot.efi` (with GNU-EFI installed in a standard package location).

## Secure Boot and installation status

The `make` output is unsigned. A separate copy has been signed with a local MOK key and staged at `/boot/efi/EFI/MinimalBoot/MinimalBoot.efi`; its public certificate is `/boot/efi/EFI/MinimalBoot/MOK.der`. The private key is root-only at `/root/minimalboot-mok/`.

An optional `MinimalBoot OS selector` entry is installed in GRUB. GRUB now shows its menu for 15 seconds, but its default remains the existing first Linux Mint entry (`GRUB_DEFAULT=0`). The UEFI firmware BootOrder is unchanged.

**The MOK certificate has not been enrolled yet.** With Secure Boot enabled, GRUB will not start the selector until you enroll it:

1. In a local terminal, run `sudo mokutil --import /boot/efi/EFI/MinimalBoot/MOK.der` and choose a one-time enrollment password. Do not send that password in chat.
2. Reboot. In MokManager, choose **Enroll MOK**, confirm, enter the one-time password, and reboot.
3. Select **MinimalBoot OS selector** from the GRUB menu to test it.

Do not disable Secure Boot. Do not select the new entry until enrollment succeeds; the existing Linux Mint default remains available.

## VM testing

The isolated OVMF test used copied EFI loaders with no host disks or network attached. The Mint shim reached GRUB; Windows Boot Manager reported a missing BCD, as expected without a Windows volume. This verifies loader handoff, not a complete OS boot. Full physical-hardware validation remains outstanding.

## Controls

- Left/right arrows: change the selected OS and pause the countdown
- Enter: start the selected OS
- Escape: pause the countdown and reset it to 10 seconds
- Countdown: automatically attempts the selected OS after 10 seconds

If a loader is missing or cannot be started, the selector stays open and displays an error.

## Current implementation

- GOP framebuffer UI with rounded OS cards, icons, labels, selection dots, and a 10-second countdown
- Discovery of Simple File System handles and UEFI `LoadImage` / `StartImage` chainloading for the two paths above
- Optional GRUB entry and 15-second menu timeout, with the original default and firmware BootOrder preserved
- Signed selector staged for local MOK enrollment; Secure Boot remains enabled
- No full OS boot or physical-hardware validation yet

## References

- GNU-EFI: https://wiki.osdev.org/GNU-EFI
- UEFI specification: https://uefi.org/specs/UEFI/2.10/index.html
