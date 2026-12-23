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

To start MinimalBoot immediately at power-on with Secure Boot enabled, use Ubuntu's signed shim as the firmware entry and place the signed MinimalBoot application beside it as `grubx64.efi`. Shim verifies the application using the enrolled MOK key and starts it directly, bypassing GRUB's menu. Configure a UEFI boot entry for `\EFI\MinimalBoot\shimx64.efi` and put it before GRUB/Linux Mint in the firmware boot order. The firmware BootOrder is not changed by this program.

MinimalBoot starts Mint through its signed Ubuntu shim (`\EFI\ubuntu\shimx64.efi`). Shim continues to GRUB, so hide GRUB's menu to boot its default Mint entry directly: set `GRUB_DEFAULT=0`, `GRUB_TIMEOUT_STYLE=hidden`, and `GRUB_TIMEOUT=0` in `/etc/default/grub`, then run `sudo update-grub`. Confirm that entry 0 is Linux Mint before applying this; the GRUB menu will no longer be shown during normal startup.

**The MOK certificate has not been enrolled yet.** With Secure Boot enabled, firmware will not start the selector until you enroll it:

1. In a local terminal, run `sudo mokutil --import /boot/efi/EFI/MinimalBoot/MOK.der` and choose a one-time enrollment password. Do not send that password in chat.
2. Reboot. In MokManager, choose **Enroll MOK**, confirm, enter the one-time password, and reboot.
3. Follow the setup steps below to add the shim-based firmware entry. Use the firmware's one-time boot menu to test it before making it the first boot entry.

Do not disable Secure Boot. Do not make MinimalBoot the first boot entry until enrollment succeeds; the existing Linux Mint firmware entry remains available as a fallback.

### Set MinimalBoot as the first boot entry

After enrolling the MOK certificate, stage shim and the signed selector next to each other:

```bash
sudo install -m 0644 /boot/efi/EFI/ubuntu/shimx64.efi /boot/efi/EFI/MinimalBoot/shimx64.efi
sudo install -m 0644 /boot/efi/EFI/MinimalBoot/MinimalBoot.efi /boot/efi/EFI/MinimalBoot/grubx64.efi
```

Create a UEFI boot entry pointing to `\EFI\MinimalBoot\shimx64.efi`. On Linux Mint, `sudo efibootmgr -v` shows existing entries and `findmnt -no SOURCE /boot/efi` identifies the EFI System Partition. Use that partition's parent disk and partition number with:

```bash
sudo efibootmgr --create --disk /dev/<disk> --part <partition-number> --label "MinimalBoot" --loader '\EFI\MinimalBoot\shimx64.efi'
```

Replace the placeholders with the values for your EFI System Partition. Check the new entry and `BootOrder` with `sudo efibootmgr -v`; use the firmware setup or boot-order controls to put MinimalBoot first. Test it once from the firmware's one-time boot menu before changing the permanent order. Keep the existing Linux Mint entry as a fallback.

To undo the staging, remove the MinimalBoot entry in firmware setup and delete only the two copied files `\EFI\MinimalBoot\shimx64.efi` and `\EFI\MinimalBoot\grubx64.efi`. Do not delete `MinimalBoot.efi` or the Ubuntu shim.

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
- Firmware boot-order setup is performed outside MinimalBoot; the program does not write firmware variables
- Shim-based Secure Boot handoff for starting MinimalBoot directly from a firmware boot entry
- Mint shim-to-GRUB handoff; configure GRUB's timeout to zero to boot its default Mint entry without showing the menu
- Signed selector staged for local MOK enrollment; Secure Boot remains enabled
- No full OS boot or physical-hardware validation yet

## References

- GNU-EFI: https://wiki.osdev.org/GNU-EFI
- UEFI specification: https://uefi.org/specs/UEFI/2.10/index.html
