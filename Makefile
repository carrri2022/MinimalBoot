ARCH := x86_64
EFIINC := /usr/include/efi
EFILIB := /usr/lib
GNUEFI := $(firstword $(wildcard /usr/lib/gnuefi /usr/lib64/gnuefi /usr/lib/x86_64-linux-gnu/gnuefi))
CRT := $(firstword $(wildcard $(GNUEFI)/crt0-efi-x86_64.o /usr/lib/crt0-efi-x86_64.o /usr/lib/x86_64-linux-gnu/crt0-efi-x86_64.o))
LDS := $(firstword $(wildcard $(GNUEFI)/elf_x86_64_efi.lds /usr/lib/elf_x86_64_efi.lds /usr/lib/x86_64-linux-gnu/elf_x86_64_efi.lds))
LIBDIR := $(dir $(firstword $(wildcard /usr/lib/libefi.a /usr/lib/x86_64-linux-gnu/libefi.a /usr/lib64/libefi.a)))
CFLAGS := -I$(EFIINC) -I$(EFIINC)/$(ARCH) -I$(EFIINC)/protocol -fpic -ffreestanding -fno-stack-protector -fshort-wchar -mno-red-zone -maccumulate-outgoing-args -DEFI_FUNCTION_WRAPPER -Wall -Wextra
all: MinimalBoot.efi
main.o: main.c
	gcc $(CFLAGS) -c $< -o $@
MinimalBoot.so: main.o
	ld -nostdlib -znocombreloc -T $(LDS) -shared -Bsymbolic $(CRT) main.o -L$(LIBDIR) -lefi -lgnuefi -o $@
MinimalBoot.efi: MinimalBoot.so
	objcopy -j .text -j .rodata -j .sdata -j .data -j .dynamic -j .dynsym -j .rel -j .rela -j .reloc -j .sbat --subsystem=10 -O pei-x86-64 $< $@
	objdump -h $@ | grep -q '\.sbat'
clean:
	rm -f main.o MinimalBoot.so MinimalBoot.efi
.PHONY: all clean
