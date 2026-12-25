# MinimalBoot

MinimalBoot is an x86-64 UEFI application with a small graphical menu for starting Linux Mint or Windows. It draws directly with the UEFI Graphics Output Protocol (GOP) and launches EFI applications on attached filesystems.

The default launch targets are:

- Linux Mint: `\EFI\ubuntu\shimx64.efi`
- Windows: `\EFI\Microsoft\Boot\bootmgfw.efi`

MinimalBoot does not install an operating system, edit firmware settings, or change the UEFI boot order. It starts EFI boot applications; it does not directly load a Linux kernel with an initrd and command line.

## Requirements

On Linux Mint or Ubuntu, install the build and signing tools:

```bash
sudo apt update
sudo apt install build-essential binutils gnu-efi sbsigntool mokutil efibootmgr
```

The machine must be booted in UEFI mode, and its EFI System Partition (ESP) must be mounted. Mint commonly mounts it at `/boot/efi`; check with:

```bash
test -d /sys/firmware/efi && echo "Booted in UEFI mode"
findmnt /boot/efi
```

## Build and sign for Secure Boot

The normal `make` output is unsigned. With Secure Boot enabled, use a signing key whose certificate is enrolled as a Machine Owner Key (MOK). Keep the private key off the ESP and out of the repository.

Create a key and certificate if you do not already have them:

```bash
mkdir -m 700 -p ~/minimalboot-keys
openssl req -new -x509 -newkey rsa:2048 -nodes \
  -keyout ~/minimalboot-keys/MOK.key \
  -out ~/minimalboot-keys/MOK.pem \
  -days 3650 -subj "/CN=MinimalBoot UEFI Signing/"
chmod 600 ~/minimalboot-keys/MOK.key
openssl x509 -in ~/minimalboot-keys/MOK.pem -outform DER \
  -out ~/minimalboot-keys/MOK.der
```

Import the public certificate, reboot, and enroll it in MokManager:

```bash
sudo mokutil --import ~/minimalboot-keys/MOK.der
sudo reboot
```

At the blue MokManager screen, choose **Enroll MOK**, confirm, enter the one-time password you chose, and reboot. Do not share that password or the private key.

Build and sign the application:

```bash
cd ~/Documents/GitHub/MinimalBoot
make -B
sbsign --key ~/minimalboot-keys/MOK.key \
  --cert ~/minimalboot-keys/MOK.pem \
  --output /tmp/MinimalBoot.signed.efi MinimalBoot.efi
sbverify --cert ~/minimalboot-keys/MOK.pem /tmp/MinimalBoot.signed.efi
```

Continue only if verification reports `Signature verification OK`. This build includes the `.sbat` metadata required by current shim versions; without it, shim can reject a correctly signed image with `Verification failed: (0x1A) Security Violation`.

## Install and boot directly to MinimalBoot

First confirm the ESP is mounted at `/boot/efi` and locate Ubuntu's signed shim:

```bash
findmnt /boot/efi
ls -l /boot/efi/EFI/ubuntu/shimx64.efi
```

Install the signed application twice. Shim looks for its second-stage EFI application as `grubx64.efi` in the same directory as the shim:

```bash
sudo install -d /boot/efi/EFI/MinimalBoot
sudo install -m 0644 /tmp/MinimalBoot.signed.efi \
  /boot/efi/EFI/MinimalBoot/MinimalBoot.efi
sudo install -m 0644 /tmp/MinimalBoot.signed.efi \
  /boot/efi/EFI/MinimalBoot/grubx64.efi
sudo install -m 0644 /boot/efi/EFI/ubuntu/shimx64.efi \
  /boot/efi/EFI/MinimalBoot/shimx64.efi
```

Create a firmware entry for the shim. Find the ESP device and its parent disk/partition:

```bash
ESP=$(findmnt -no SOURCE /boot/efi)
lsblk -no NAME,PKNAME,PARTN "$ESP"
```

For example, if the ESP is `/dev/sda1`, use disk `/dev/sda` and partition `1`. Create the entry without changing the current boot order:

```bash
sudo efibootmgr --create-only \
  --disk /dev/sda --part 1 \
  --label "MinimalBoot" \
  --loader '\EFI\MinimalBoot\shimx64.efi'
```

Record the new `BootXXXX` number shown in the output. Test it once without making it the permanent default:

```bash
sudo efibootmgr --bootnext XXXX
sudo reboot
```

Replace `XXXX` with the four-digit number, without the `Boot` prefix. After confirming that the machine reaches the selector, make it first in the permanent order. Read the current order with `sudo efibootmgr -v`, then place the MinimalBoot number first and preserve the other entry numbers after it. For example, if the entries are `0000,0002,0003,0001,0004` and MinimalBoot is `0001`:

```bash
sudo efibootmgr --bootorder 0001,0000,0002,0003,0004
sudo efibootmgr
```

Check that `BootOrder` begins with the MinimalBoot number. The `Boot0000* Ubuntu` label will still say “Ubuntu”; the order is controlled by the separate `BootOrder` line. Keep the Ubuntu entry as a fallback.

## Boot Mint without showing GRUB

MinimalBoot starts Mint's signed shim, which then starts the GRUB configuration installed by Mint. To make Mint's default GRUB entry start without showing the menu, keep `GRUB_DEFAULT=0` and set these values in `/etc/default/grub`:

```text
GRUB_DEFAULT=0
GRUB_TIMEOUT_STYLE=hidden
GRUB_TIMEOUT=0
GRUB_RECORDFAIL_TIMEOUT=0
```

Confirm that entry 0 is Linux Mint before hiding the menu. Apply the settings:

```bash
sudo update-grub
sudo grub-editenv /boot/grub/grubenv unset recordfail
```

On Mint systems where `30_os-prober` adds a later menu timeout, the generated configuration may override the hidden timeout. Inspect `/boot/grub/grub.cfg` near its end. If it sources `/boot/grub/custom.cfg`, edit that file with `sudoedit /boot/grub/custom.cfg` and append the following lines, preserving any existing content:

```text
set timeout_style=hidden
set timeout=0
```

Then run `sudo update-grub` again. These settings affect the GRUB menu for normal Mint boots; hold **Shift** or **Esc** during startup if you need to access GRUB for recovery (key behavior varies by firmware).

## Add another operating system

MinimalBoot launches EFI applications by path, so use the target operating system's EFI boot manager or signed shim—not a Linux kernel file. Find EFI files on the ESP with:

```bash
find /boot/efi/EFI -maxdepth 3 -type f -iname '*.efi'
```

Examples of common paths include:

- Debian: `\EFI\debian\shimx64.efi`
- Fedora: `\EFI\fedora\shimx64.efi`
- Windows: `\EFI\Microsoft\Boot\bootmgfw.efi`

The actual path depends on the installation. Make sure the target file exists on an EFI filesystem that firmware can read.

The current selector has two choices. To add another, update the matching parts of [main.c](./main.c) together:

1. Add the new EFI path to the `paths` array in `start_selected_image`.
2. Add its name and icon in `draw`, keeping each index aligned with the path array.
3. Change the card loop and indicator-dot loop in `draw` to use the new number of choices.
4. Replace the two-choice `selected=1-selected` navigation with wraparound indexing: for right, `(selected + 1) % OS_COUNT`; for left, `(selected + OS_COUNT - 1) % OS_COUNT`.
5. Update the boot-status text in `draw` for the added OS.
6. Build, sign, verify, and test the new entry before relying on it as a default.

Secure Boot trust is OS-specific: MinimalBoot's MOK enrollment authorizes the selector through the Ubuntu shim, but it does not automatically enroll that key into another distribution's shim. A distribution's shim must trust the EFI loader it starts, or that loader must be signed by a key it trusts. Test each added OS with Secure Boot enabled and retain a known-good firmware boot entry.

## Change the icons and labels

The icons are drawn in code rather than loaded from image files:

- `draw_mint_icon` draws the green Mint tile and its letter.
- `draw_windows_icon` draws the four blue panes.
- `draw` decides which icon and label appears on each card.

To customize an icon, edit the corresponding drawing function or add another one, then call it from the icon-selection block in `draw`. The drawing helpers use framebuffer coordinates, colors from `col(red, green, blue)`, rectangles, and rounded rectangles. Keep drawing inside the supplied `size` so the icon scales with the card.

Labels use a built-in 5-by-7 bitmap font. The `glyph_chars` string and `glyphs` table in [main.c](./main.c) are parallel: each row set in `glyphs` corresponds to the character at the same index in `glyph_chars`. Add glyph data in the same order if a label needs a character the font does not contain.

After editing, run `make -B`, sign the new `MinimalBoot.efi`, and verify the signature before copying it to the ESP. Retest with `BootNext` before changing the permanent boot order.

## Controls

- Left/right arrows: change the selected operating system and pause the countdown
- Enter: start the selected operating system
- Escape: pause the countdown and reset it to 10 seconds
- Countdown: automatically attempts the selected operating system after 10 seconds

If a loader is missing or cannot be started, MinimalBoot stays open and displays an error.

## Implementation notes

- x86-64 UEFI application built with GNU-EFI.
- Uses GOP for the framebuffer UI and Simple File System handles to locate EFI loaders.
- Uses UEFI `LoadImage` and `StartImage` for chainloading.
- Includes SBAT metadata for current shim versions; sign the final PE/COFF application after building.
- Does not write firmware variables or alter the boot order.
- Secure Boot handoff to the selector was tested in an isolated OVMF VM. Complete Mint and Windows boots should be verified on a machine with those OS installations.

## References

- GNU-EFI: https://wiki.osdev.org/GNU-EFI
- UEFI specification: https://uefi.org/specs/UEFI/2.10/index.html
