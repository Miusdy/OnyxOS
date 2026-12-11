#define NPROC       64                // maximum number of processes
#define NCPU        8                 // maximum number of CPUs
#define NOFILE      16                // open files per process
#define NFILE       100               // open files per system
#define NINODE      50                // maximum number of active i-nodes
#define NDEV        10                // maximum major device number
#define ROOTDEV     1                 // device number of file system root disk
#define MAXARG      32                // max exec arguments
#define MAXOPBLOCKS 10                // max # of blocks any FS op writes
#define LOGBLOCKS   (MAXOPBLOCKS * 3) // max data blocks in on-disk log
#define NBUF        (MAXOPBLOCKS * 3) // size of disk block cache
#define FSSIZE      3600              // size of file system in blocks
// Inode slots on the device.  mkfs writes this into the superblock, so it
// lives with the other layout constants; the kernel needs the same number
// for the fixed-size tables of the check() invariant scanner.
#define NINODES   200
#define MAXPATH   128 // maximum file path name
#define USERSTACK 1   // user stack pages

// 3600 blocks: 47 metadata + 3553 data, still one bitmap block (BPB is
// 8192).  The image is never loaded into memory, and log and buffer
// capacity derive from MAXOPBLOCKS, not from disk size, so the only
// cost of a larger FSSIZE is image bytes.  It was raised from 3200 when
// the programs alone left fewer free blocks than mmaptest needs to
// write a maximum-size file (MAXFILE 266 + 1 indirect) on the Linux CI
// build.
