K=kernel
U=user
VERSION := $(shell cat VERSION)
PKG = onyxos-v$(VERSION)

OBJS = \
  $K/entry.o \
  $K/start.o \
  $K/console.o \
  $K/printk.o \
  $K/uart.o \
  $K/kalloc.o \
  $K/spinlock.o \
  $K/string.o \
  $K/main.o \
  $K/vm.o \
  $K/mmap.o \
  $K/proc.o \
  $K/swtch.o \
  $K/trampoline.o \
  $K/trap.o \
  $K/trace.o \
  $K/check.o \
  $K/prof.o \
  $K/syscall.o \
  $K/sysproc.o \
  $K/bio.o \
  $K/fs.o \
  $K/log.o \
  $K/sleeplock.o \
  $K/file.o \
  $K/pipe.o \
  $K/exec.o \
  $K/sysfile.o \
  $K/kernelvec.o \
  $K/plic.o \
  $K/virtio_disk.o \
  $K/virtio_console.o \
  $K/fail.o

# riscv64-unknown-elf- or riscv64-linux-gnu-
# perhaps in /opt/riscv/bin
#TOOLPREFIX = 

# Try to infer the correct TOOLPREFIX if not set
ifndef TOOLPREFIX
TOOLPREFIX := $(shell if riscv64-unknown-elf-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-unknown-elf-'; \
	elif riscv64-elf-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-elf-'; \
	elif riscv64-none-elf-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-none-elf-'; \
	elif riscv64-linux-gnu-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-linux-gnu-'; \
	elif riscv64-unknown-linux-gnu-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-unknown-linux-gnu-'; \
	else echo "***" 1>&2; \
	echo "*** Error: Couldn't find a riscv64 version of GCC/binutils." 1>&2; \
	echo "*** To turn off this error, run 'gmake TOOLPREFIX= ...'." 1>&2; \
	echo "***" 1>&2; exit 1; fi)
endif

QEMU = qemu-system-riscv64
MIN_QEMU_VERSION = 7.2

CC = $(TOOLPREFIX)gcc
LD = $(TOOLPREFIX)ld
OBJCOPY = $(TOOLPREFIX)objcopy
OBJDUMP = $(TOOLPREFIX)objdump

# Deterministic builds.
DETFLAGS = -ffile-prefix-map=$(CURDIR)=.

CFLAGS = -Wall -Werror -Wno-unknown-attributes -O -fno-omit-frame-pointer -ggdb -gdwarf-2
CFLAGS += $(DETFLAGS)
CFLAGS += -march=rv64gc
CFLAGS += -std=gnu99
CFLAGS += -MD
CFLAGS += -mcmodel=medany
CFLAGS += -ffreestanding
CFLAGS += -fno-common -nostdlib
CFLAGS += -fno-builtin-strncpy -fno-builtin-strncmp -fno-builtin-strlen -fno-builtin-memset
CFLAGS += -fno-builtin-memmove -fno-builtin-memcmp -fno-builtin-log -fno-builtin-bzero
CFLAGS += -fno-builtin-strchr -fno-builtin-exit -fno-builtin-malloc -fno-builtin-putc
CFLAGS += -fno-builtin-free
CFLAGS += -fno-builtin-memcpy -Wno-main
CFLAGS += -fno-builtin-printf -fno-builtin-fprintf -fno-builtin-vprintf
CFLAGS += -I.
CFLAGS += $(shell $(CC) -fno-stack-protector -E -x c /dev/null >/dev/null 2>&1 && echo -fno-stack-protector)

# Disable PIE when possible (for Ubuntu 16.10 toolchain)
ifneq ($(shell $(CC) -dumpspecs 2>/dev/null | grep -e '[^f]no-pie'),)
CFLAGS += -fno-pie -no-pie
endif
ifneq ($(shell $(CC) -dumpspecs 2>/dev/null | grep -e '[^f]nopie'),)
CFLAGS += -fno-pie -nopie
endif

LDFLAGS = -z max-page-size=4096

$K/kernel: $(OBJS) $K/kernel.ld
	$(LD) $(LDFLAGS) -T $K/kernel.ld -o $K/kernel $(OBJS) 
	$(OBJDUMP) -S $K/kernel > $K/kernel.asm
	$(OBJDUMP) -t $K/kernel | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $K/kernel.sym

$K/%.o: $K/%.S
	$(CC) -march=rv64gc -g $(DETFLAGS) -c -o $@ $<

tags: $(OBJS)
	etags kernel/*.S kernel/*.c

ULIB = $U/ulib.o $U/usys.o $U/printf.o $U/umalloc.o

_%: %.o $(ULIB) $U/user.ld
	$(LD) $(LDFLAGS) -T $U/user.ld -o $@ $(filter %.o,$^)
	$(OBJDUMP) -S $@ > $*.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $*.sym

$U/usys.S : $U/usys.pl
	perl $U/usys.pl > $U/usys.S

$U/usys.o : $U/usys.S
	$(CC) $(CFLAGS) -c -o $U/usys.o $U/usys.S

$U/_forktest: $U/forktest.o $(ULIB)
	# forktest has less library code linked in - needs to be small
	# in order to be able to max out the proc table.
	$(LD) $(LDFLAGS) -N -e main -Ttext 0 -o $U/_forktest $U/forktest.o $U/ulib.o $U/usys.o
	$(OBJDUMP) -S $U/_forktest > $U/forktest.asm

# true and false only call exit(), so they link their own object and
# the syscall stubs, with main as the entry point.  Linked the usual
# way they cost about 39 image blocks each, which is enough to push
# the image below what mmaptest needs to write a maximum-size file.
$U/_true: $U/true.o $U/usys.o
	$(LD) $(LDFLAGS) -N -e main -Ttext 0 -o $@ $U/true.o $U/usys.o
	$(OBJDUMP) -S $@ > $U/true.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $U/true.sym

$U/_false: $U/false.o $U/usys.o
	$(LD) $(LDFLAGS) -N -e main -Ttext 0 -o $@ $U/false.o $U/usys.o
	$(OBJDUMP) -S $@ > $U/false.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $U/false.sym

# These five link without the library, so they must not use static data:
# the kernel does not set gp for user processes and gp-relative access
# would fault.  -msmall-data-limit=0 keeps their data out of .sdata.
$U/true.o $U/false.o $U/pwd.o $U/cp.o $U/excltest.o: $U/%.o: $U/%.c
	$(CC) $(CFLAGS) -msmall-data-limit=0 -c -o $@ $<

# excltest needs open/close/fstat/unlink and nothing else.
$U/_excltest: $U/excltest.o $U/usys.o
	$(LD) $(LDFLAGS) -N -e main -Ttext 0 -o $@ $U/excltest.o $U/usys.o
	$(OBJDUMP) -S $@ > $U/excltest.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $U/excltest.sym

# cp needs open/read/write/close/fstat and nothing else, so it links the
# same way: the library would add about 32 image blocks.
$U/_cp: $U/cp.o $U/usys.o
	$(LD) $(LDFLAGS) -N -e main -Ttext 0 -o $@ $U/cp.o $U/usys.o
	$(OBJDUMP) -S $@ > $U/cp.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $U/cp.sym

# pwd needs open/read/close/fstat/write and nothing else, so it links
# the same way: the library would add about 32 image blocks.
$U/_pwd: $U/pwd.o $U/usys.o
	$(LD) $(LDFLAGS) -N -e main -Ttext 0 -o $@ $U/pwd.o $U/usys.o
	$(OBJDUMP) -S $@ > $U/pwd.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $U/pwd.sym

$U/_login $U/_passwd: $U/account.o common/auth.o

mkfs/mkfs: mkfs/mkfs.c $K/fs.h $K/param.h common/auth.c common/auth.h
	gcc -Wno-unknown-attributes -I. -o mkfs/mkfs mkfs/mkfs.c common/auth.c

# Prevent deletion of intermediate files, e.g. cat.o, after first build, so
# that disk image changes after first build are persistent until clean.  More
# details:
# http://www.gnu.org/software/make/manual/html_node/Chained-Rules.html
.PRECIOUS: %.o

UPROGS=\
	$U/_cat\
	$U/_echo\
	$U/_forktest\
	$U/_grep\
	$U/_init\
	$U/_kill\
	$U/_ln\
	$U/_ls\
	$U/_mkdir\
	$U/_rm\
	$U/_sh\
	$U/_stressfs\
	$U/_usertests\
	$U/_grind\
	$U/_wc\
	$U/_zombie\
	$U/_logstress\
	$U/_forphan\
	$U/_dorphan\
	$U/_sync\
	$U/_true\
	$U/_false\
	$U/_pwd\
	$U/_cp\
	$U/_excltest\
	$U/_sleep\
	$U/_ps\
	$U/_free\
	$U/_dmesg\
	$U/_top\
	$U/_neofetch\
	$U/_cputest\
	$U/_df\
	$U/_waitxtest\
	$U/_help\
	$U/_priotest\
	$U/_kmemtest\
	$U/_cowtest\
	$U/_testrun\
	$U/_mixstress\
	$U/_sigtest\
	$U/_id\
	$U/_idtest\
	$U/_chmod\
	$U/_permtest\
	$U/_login\
	$U/_passwd\
	$U/_whoami\
	$U/_privtest\
	$U/_mmaptest\
	$U/_fslimit\
	$U/_trace\
	$U/_tracetest\
	$U/_check\
	$U/_agent\
	$U/_prof\
	$U/_proftest\
	$U/_mv\
	$U/_renametest\
	$U/_failtest\

# toy objects skip debug info: mkfs copies whole user binaries into the
# image, and the entertainment image budget counts every byte of _toy.
$U/toy.o $U/toy_util.o $U/toy_fortune.o $U/toy_postcard.o $U/toy_maze.o \
	$U/toy_aquarium.o $U/toy_life.o: $U/%.o: $U/%.c
	$(CC) $(CFLAGS) -g0 -c -o $@ $<

$U/_toy: $U/toy.o $U/toy_util.o $U/toy_fortune.o $U/toy_postcard.o \
	$U/toy_maze.o $U/toy_aquarium.o $U/toy_life.o $(ULIB) $U/user.ld
	$(LD) $(LDFLAGS) -T $U/user.ld -o $@ $(filter %.o,$^)
	$(OBJDUMP) -S $@ > $U/toy.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $U/toy.sym

fs.img: mkfs/mkfs README $(UPROGS)
	mkfs/mkfs fs.img README $(UPROGS)

# Optional entertainment image (batch 27): the default image above does not
# contain toy; this one adds user/_toy without changing any default target.
TOYS = $U/_toy

fs-toys.img: mkfs/mkfs README $(UPROGS) $(TOYS)
	mkfs/mkfs fs-toys.img README $(UPROGS) $(TOYS)

-include kernel/*.d user/*.d common/*.d

clean: 
	rm -f *.tex *.dvi *.idx *.aux *.log *.ind *.ilg \
	*/*.o */*.d */*.asm */*.sym \
	$K/kernel fs.img fs-toys.img \
	mkfs/mkfs .gdbinit \
        $U/usys.S \
	$(UPROGS) $(TOYS)
	rm -rf dist

# try to generate a unique GDB port
GDBPORT = $(shell expr `id -u` % 5000 + 25000)
# QEMU's gdb stub command line changed in 0.11
QEMUGDB = $(shell if $(QEMU) -help | grep -q '^-gdb'; \
	then echo "-gdb tcp::$(GDBPORT)"; \
	else echo "-s -p $(GDBPORT)"; fi)
ifndef CPUS
CPUS := 3
endif

FSIMG ?= fs.img
QEMUOPTS = -machine virt -bios none -kernel $K/kernel -m 128M -smp $(CPUS) -nographic
QEMUOPTS += -global virtio-mmio.force-legacy=false
QEMUOPTS += -drive file=$(FSIMG),if=none,format=raw,id=x0
QEMUOPTS += -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0
QEMUOPTS += $(QEMUEXTRA)

qemu: check-qemu-version $K/kernel fs.img
	$(QEMU) $(QEMUOPTS)

# Entertainment image: same kernel and QEMU options, but fs-toys.img holds
# toy in addition to the regular programs.
qemu-toys: FSIMG = fs-toys.img
qemu-toys: check-qemu-version $K/kernel fs-toys.img
	$(QEMU) $(QEMUOPTS)

# DevLink.  `make dev' is `make qemu' plus a virtio-serial port in slot 1,
# wired to a UNIX socket the host tools connect to.  The socket lives in a
# temporary path and is removed by QEMU on exit; plain `make qemu' loads no
# device at all, so the default path is unchanged.
ifndef DEVSOCKET
DEVSOCKET := $(HOME)/.onyx-dev/dev.sock
dev: dev-socket-dir
.PHONY: dev-socket-dir
dev-socket-dir:
	@mkdir -p -m 700 "$(HOME)/.onyx-dev" && chmod 700 "$(HOME)/.onyx-dev"
endif
dev: QEMUEXTRA += -chardev socket,id=devlink,path="$(DEVSOCKET)",server=on,wait=off
dev: QEMUEXTRA += -device virtio-serial-device,bus=virtio-mmio-bus.1
dev: QEMUEXTRA += -device virtconsole,chardev=devlink,name=agent
dev: check-qemu-version $K/kernel fs.img
	@umask 077 && $(QEMU) $(QEMUOPTS)

# Rebuild user programs on save and run them through the same session.
# Needs a running `make dev' in another terminal.
dev-reload:
	@python3 tools/onyxctl.py --socket "$(DEVSOCKET)" watch $${WATCH:-user}

# End-to-end DevLink test: boots its own `make dev' with a private socket.
devlink-test: check-qemu-version $K/kernel fs.img
	python3 tests/test-devlink.py

.gdbinit: .gdbinit.tmpl-riscv
	sed "s/:1234/:$(GDBPORT)/" < $^ > $@

qemu-gdb: $K/kernel .gdbinit fs.img
	@echo "*** Now run 'gdb' in another window." 1>&2
	$(QEMU) $(QEMUOPTS) -S $(QEMUGDB)

print-gdbport:
	@echo $(GDBPORT)

QEMU_VERSION := $(shell $(QEMU) --version | head -n 1 | sed -E 's/^QEMU emulator version ([0-9]+\.[0-9]+)\..*/\1/')
check-qemu-version:
	@if [ "$(shell echo "$(QEMU_VERSION) >= $(MIN_QEMU_VERSION)" | bc)" -eq 0 ]; then \
		echo "ERROR: Need qemu version >= $(MIN_QEMU_VERSION)"; \
		exit 1; \
	fi

CLANG_FORMAT ?= clang-format
.PHONY: fmt
fmt:
	$(CLANG_FORMAT) -i $(wildcard kernel/*.[ch] user/*.[ch] mkfs/*.c common/*.[ch])

# Run the same suites as CI, serially because the guests share fs.img.
PYTHON ?= python3
.PHONY: test test-common test-guest test-toys
test:
	$(MAKE) test-common
	$(MAKE) test-guest CPUS=1
	$(MAKE) test-guest CPUS=3

test-toys: check-qemu-version $K/kernel fs-toys.img
	CPUS=$(CPUS) $(PYTHON) tests/test-toys.py

# Release package: source from HEAD plus the prebuilt kernel and both disk
# images, wrapped in dist/onyxos-v<version>.tar.gz with checksums.  Commit
# first so the archived source and VERSION match.
.PHONY: package
package: kernel/kernel fs.img fs-toys.img
	@if [ -n "$$(git status --porcelain)" ]; then \
		echo "package: working tree is dirty; commit first" >&2; exit 1; \
	fi
	rm -rf dist/$(PKG) dist/$(PKG).tar.gz dist/$(PKG).tar.gz.sha256
	mkdir -p dist
	git archive --format=tar --prefix=$(PKG)/ HEAD | tar -x -C dist
	cp kernel/kernel dist/$(PKG)/kernel/kernel
	cp fs.img fs-toys.img dist/$(PKG)/
	cd dist/$(PKG) && python3 -c 'import hashlib, pathlib; files=["kernel/kernel","fs.img","fs-toys.img"]; print("\n".join(f"{hashlib.sha256(pathlib.Path(f).read_bytes()).hexdigest()}  {f}" for f in files))' > SHA256SUMS
	tar -czf dist/$(PKG).tar.gz -C dist $(PKG)
	python3 -c 'import hashlib, pathlib; p=pathlib.Path("dist/$(PKG).tar.gz"); pathlib.Path(str(p)+".sha256").write_text(hashlib.sha256(p.read_bytes()).hexdigest()+"  "+p.name+"\n")'
	@echo "package: dist/$(PKG).tar.gz"

test-common: $K/kernel fs.img
	$(PYTHON) tests/test-harness.py
	$(PYTHON) tests/test-auth.py
	$(PYTHON) tests/test-syscalls.py
	$(PYTHON) tests/test-tools.py --qemu

test-guest: $K/kernel fs.img
	CPUS=$(CPUS) $(PYTHON) tests/test-stage3.py
	CPUS=$(CPUS) $(PYTHON) tests/test-shell.py
	CPUS=$(CPUS) $(PYTHON) tests/test-xv6.py dedicated
	CPUS=$(CPUS) $(PYTHON) tests/test-devlink.py
	CPUS=$(CPUS) $(PYTHON) tests/test-xv6.py usertests
	CPUS=$(CPUS) $(PYTHON) tests/test-xv6.py crash
