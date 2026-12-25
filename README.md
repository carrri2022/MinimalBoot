# MinimalBoot

MinimalBoot is an x86-64 UEFI graphical selector for Linux Mint and Windows 8.1. It renders a dark, rounded-card interface and can chainload the operating-system EFI files from a filesystem visible to firmware:

- Linux Mint: `\EFI\ubuntu\shimx64.efi`
- Windows 8.1: `\EFI\Microsoft\Boot\bootmgfw.efi`

The Mint entry starts Ubuntu's signed shim, which then continues through the installed GRUB configuration. MinimalBoot itself does not write disks or firmware variables.

## Build on Linux Mint

```bash
sudo apt update
sudo apt install build-essential binutils gnu-efi sbsigntool mokutil efibootmgr
make
```

This produces `MinimalBoot.efi` (with GNU-EFI installed in a standard package location).

## Secure Boot and installation status

The `make` output is unsigned. For Secure Boot, sign the built application with a key whose certificate is enrolled as a MOK. The application includes SBAT metadata required by current shim versions.

The earlier signed build did not contain an `.sbat` section. Current shim versions require SBAT metadata for second-stage EFI applications and reject images without it with `Verification failed: (0x1A) Security Violation`. Rebuild and re-sign the updated image; checking the old image's signature alone does not fix this rejection.

To start MinimalBoot immediately at power-on with Secure Boot enabled, use Ubuntu's signed shim as the firmware entry and place the signed MinimalBoot application beside it as `grubx64.efi`. Shim verifies the application using the enrolled MOK key and starts it directly, bypassing GRUB's menu. Configure a UEFI boot entry for `\EFI\MinimalBoot\shimx64.efi` and put it before GRUB/Linux Mint in the firmware boot order. The firmware BootOrder is not changed by this program.

MinimalBoot starts Mint through its signed Ubuntu shim (`\EFI\ubuntu\shimx64.efi`). Shim continues to GRUB, so configure GRUB to boot its default Mint entry without showing the menu. Set `GRUB_DEFAULT=0`, `GRUB_TIMEOUT_STYLE=hidden`, `GRUB_TIMEOUT=0`, and `GRUB_RECORDFAIL_TIMEOUT=0` in `/etc/default/grub`, then run `sudo update-grub`. Confirm that entry 0 is Linux Mint before applying this; the GRUB menu will no longer be shown during normal startup.

With Secure Boot enabled, shim will not start the selector until you enroll its signing certificate:

1. In a local terminal, run `sudo mokutil --import /boot/efi/EFI/MinimalBoot/MOK.der` and choose a one-time enrollment password. Do not send that password in chat.
2. Reboot. In MokManager, choose **Enroll MOK**, confirm, enter the one-time password, and reboot.
3. Follow the setup steps below to add the shim-based firmware entry. Use the firmware's one-time boot menu to test it before making it the first boot entry.

Do not disable Secure Boot. Do not make MinimalBoot the first boot entry until enrollment succeeds; the existing Linux Mint firmware entry remains available as a fallback.

### Set MinimalBoot as the first boot entry

Rebuild and sign the selector with the same key/certificate used for MOK enrollment. Verify the signature before replacing either EFI file:

```bash
cd ~/Documents/GitHub/MinimalBoot
make -B
sudo sbsign --key /root/minimalboot-mok/MOK.key \
  --cert /root/minimalboot-mok/MOK.pem \
  --output /tmp/MinimalBoot.signed.efi MinimalBoot.efi
sudo sbverify --cert /root/minimalboot-mok/MOK.pem /tmp/MinimalBoot.signed.efi
```

Continue only if verification reports `Signature verification OK`. Stage the verified selector under both names, and copy Ubuntu's signed shim alongside it:

```bash
sudo install -m 0644 /tmp/MinimalBoot.signed.efi /boot/efi/EFI/MinimalBoot/MinimalBoot.efi
sudo install -m 0644 /tmp/MinimalBoot.signed.efi /boot/efi/EFI/MinimalBoot/grubx64.efi
sudo install -m 0644 /boot/efi/EFI/ubuntu/shimx64.efi /boot/efi/EFI/MinimalBoot/shimx64.efi
```

Create a UEFI boot entry pointing to `\EFI\MinimalBoot\shimx64.efi` if one does not already exist. On Linux Mint, `sudo efibootmgr -v` shows existing entries and `findmnt -no SOURCE /boot/efi` identifies the EFI System Partition. Use that partition's parent disk and partition number with:

```bash
sudo efibootmgr --create --disk /dev/<disk> --part <partition-number> --label "MinimalBoot" --loader '\EFI\MinimalBoot\shimx64.efi'
```

Replace the placeholders with the values for your EFI System Partition. Check the new entry and `BootOrder` with `sudo efibootmgr -v`. Test it once using its entry number with `sudo efibootmgr --bootnext <number>` and reboot. If it works, use the firmware setup or boot-order controls to put MinimalBoot first. Keep the existing Linux Mint entry as a fallback.

To hide the Mint GRUB menu, edit `/etc/default/grub`, confirm entry 0 is Mint, set the four `GRUB_...` values listed above, then run `sudo update-grub`. If a stale boot-failure flag still causes the menu to appear, clear it with `sudo grub-editenv /boot/grub/grubenv unset recordfail`.

To undo the staging, remove the MinimalBoot entry in firmware setup and delete only the two copied files `\EFI\MinimalBoot\shimx64.efi` and `\EFI\MinimalBoot\grubx64.efi`. Do not delete `MinimalBoot.efi` or the Ubuntu shim.

## VM testing

In an isolated OVMF Secure Boot test with a disposable enrolled MOK and no host disks or network, the old signed image reproduced the `0x1A` verification error, while the rebuilt image with SBAT metadata launched the MinimalBoot UI through shim. This validates the direct shim handoff; booting Mint or Windows still requires testing on the machine with those OS installations, and full physical-hardware validation remains outstanding.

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
- Mint shim-to-GRUB handoff; set GRUB's menu and record-failure timeouts to zero to boot its default Mint entry without showing the menu
- Signed selector includes SBAT metadata and can be verified by shim after its signing certificate is enrolled as a MOK
- No full OS boot or physical-hardware validation yet

## References

- GNU-EFI: https://wiki.osdev.org/GNU-EFI
- UEFI specification: https://uefi.org/specs/UEFI/2.10/index.html
