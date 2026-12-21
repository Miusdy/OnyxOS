// Sampling profiler: table layout shared by kernel and user space.
//
// The kernel records one interrupted PC per timer tick; user space receives
// raw addresses and turns them into function names with tools/symbolize.py.
// No symbol table is embedded in the kernel image.
//
// This header is included from both worlds, so it must not include anything:
// uint64/uint32 come from kernel/types.h (the kernel includes it directly,
// user programs include it before user/user.h).

#ifndef XV6_PROF_H
#define XV6_PROF_H

// Power of two.  2048 slots x 24 bytes = 48 KiB of static memory, which at
// 10 Hz holds well over a minute of distinct hot addresses.
#define PROF_SLOTS 2048

#define PROF_START 0
#define PROF_STOP  1
#define PROF_CLEAR 2
// Set the sampling interval in microseconds (0 restores the default 100 ms
// tick).  Valid values are PROF_MIN_US..PROF_MAX_US; the kernel programs an
// earlier timer interrupt for the active interval and still advances ticks
// and CPU accounting only once per 100 ms.
#define PROF_RATE   3
#define PROF_MIN_US 100
#define PROF_MAX_US 100000

#define PROF_KERNEL 0
#define PROF_USER   1

// One slot.  mode is PROF_USER when the tick interrupted user space.
struct prof_rec {
  uint64 pc;
  uint32 pid;
  uint32 count;
  uint8 mode;
  uint8 pad[7];
};

#endif
