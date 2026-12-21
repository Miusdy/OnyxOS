# Changelog

OnyxOS 按能力阶段与批次交付，版本记录从首个正式版本 `v1.0.0` 开始。

## v1.0.1 — 2026-12-21

文档与发行封装版本，不改变内核或用户程序行为。

### 新增

- `ABOUT.md`：项目简介、设计理念、主要特性、快速开始、发行包内容、验证方式、边界与许可证说明。
- `VERSION`：版本号 `1.0.1`；`Makefile` 新增 `make package`，从 `HEAD` 归档源码并附预编译 `kernel/kernel`、`fs.img`、`fs-toys.img`、`run.sh`、`SHA256SUMS`，生成 `dist/onyxos-v1.0.1.tar.gz` 与 `.sha256` 校验文件。
- `run.sh`：直接运行发行包内的预编译内核与镜像（`./run.sh [CPUS]`，`IMG=fs-toys.img ./run.sh` 使用娱乐镜像），无需重新编译。
- GitHub Release 附件：`onyxos-v1.0.1.tar.gz` 与 `onyxos-v1.0.1.tar.gz.sha256`。

### 验证

- `make fmt && git diff --exit-code` 无差异；`make package` 生成的压缩包解压后 `./run.sh` 可启动默认镜像，`IMG=fs-toys.img ./run.sh` 可运行 `/toy selftest`。
- 默认镜像与娱乐镜像的构建、回归结果与 v1.0.0 相同（本次未改内核或用户程序代码）；推送后以 GitHub Actions 结果为准。

## v1.0.0 — 2026-12-21

首个正式版本。项目从 xv6-riscv 骨架演进为带自有交互、诊断工具链与娱乐镜像的个性化 RISC-V 64 位操作系统；阶段一至五与批次 13–27 全部交付，默认镜像与可选娱乐镜像均通过单核/三核回归。

### 核心系统与安全

- 进程、CPU 时间、RSS、空闲内存与磁盘用量观测：`psinfo()` / `sysinfo()` / `fsinfo()` → `ps`、`top`、`free`、`df`、`neofetch`。
- 调度优先级与老化、写时复制（COW）fork、私有 `mmap` 按需分页与 COW 回收。
- 信号与终端作业控制：`sigaction`/`sigmask`/`sigreturn`、进程组、`jobs`/`fg`/`bg`。
- 用户身份与权限：PBKDF2 口令认证、`login`/`passwd`、root/alice/bob 账户、`chmod`/`chown`、`setuid`/`setgid`、`umask`。
- 内核不变式检查 `check`（含页表物理页引用审计与 `--share`）、采样剖析 `prof`（默认 100 ms，可调 100–100000 us）、故障注入 `failctl`/`failtest`（`kalloc`、`copyout`、`writei`、`dirlink`、`log_commit`）。

### 文件系统与 Shell

- 目录与容量边界（`fslimit`）、`O_EXCL` 与最小 `cp`、用户态 `pwd`、`rename`/`mv`（含目录跨目录移动与 `..` 更新）、`umask` 与 Shell 内建。
- `rename` 崩溃恢复用例与孤儿 inode/目录回收回归。
- Shell：`$?`、`&&`/`||`、单双引号、`$NAME`/`export`、`*`/`?` 通配符、shebang、`/etc/rc`、`sleep` 与命令查找。
- 命令退出状态约定：成功 0、操作/I/O 失败 1、用法错误 2（覆盖 `mkdir`、`rm`、`ls`、`echo`、`cat`、`true`、`false`、`pwd`、`cp`）。

### 开发设施

- 宿主工具：`tools/onyxfs.py`（`ls`/`cat`/`stat`/`fsck`/`put`）、`tools/symbolize.py`、`tools/onyxctl.py`。
- 系统调用追踪 `trace`/`tracetest`；DevLink 客户机控制通道 `make dev` 与 `onyxctl`，支持 `ping`/`exec`/`exec --stream`/`put`/`get`/`stat`/`klog`/`watch`。
- 内核日志环形缓冲区、panic 回溯与宿主符号化。

### 可选娱乐镜像

- 默认 `fs.img` 保持干净；`make fs-toys.img` / `make qemu-toys` 提供独立娱乐镜像，内含统一入口 `toy`：
  - `fortune`（24 条系统签语，`--seed` 可重现）
  - `postcard`（stdin 明信片、控制字符清洗、8×38 排版与黑曜石邮戳）
  - `maze`（21×11 页表洞穴，可重现地图、死路纸条、碎片、提示与结果卡）
  - `aquarium`（60×18 进程水族箱，`pause()` 驱动动画）
  - `life`（40×12 生命游戏，`block`/`blinker`/`glider`）
  - `selftest`（6 组纯逻辑自检）
- 娱乐镜像比默认镜像多 64 块（64 KiB），默认回归集合不受影响。

### 质量与验证

- 宿主测试、阶段三认证/Shell/专用测试、`usertests`、崩溃恢复、DevLink、`toy` 测试均纳入 CI；Linux 单核/三核与 macOS 构建全部通过。
- 最新验证提交的 CI：Linux `CPUS=1`/`CPUS=3` 与 macOS 全部成功。
- 镜像预算（macOS 构建实测）：默认 `fs.img` `mkfs` 2875 块、启动后 `df` 2878/3600（余 722）、inode 73/200；`fs-toys.img` `mkfs` 2939 块、`df` 2942/3600（余 658）、inode 74/200。

### 范围与限制

- 运行环境为 QEMU virt（RISC-V 64 位），未在真实硬件验证；不提供生产级稳定性、安全隔离或 POSIX 兼容性保证。
- 方向级能力（VFS/挂载、网络、用户线程、内存压力/swap、共享映射/写回/`mprotect`/可执行映射）未包含在本版本，需单独立项。
- 详细边界见 [README.md 的“已知限制”](README.md#已知限制)，完整设计与验收记录见 [开发手册](docs/README.md) 与 [未完成部分实施计划](docs/next-plan.md)。
