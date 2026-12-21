# About OnyxOS

OnyxOS 是一个基于 **xv6-riscv** 演进的 RISC-V 64 位操作系统。它保留 xv6 小巧、可读的内核骨架，在其上按「每批只增加一个可独立验证的能力」的节奏，补齐进程观测、内存与虚拟内存、身份权限、Shell 体验、诊断工具链，以及一个可选的 ASCII 娱乐镜像，形成一套有自己交互风格和开发体验的个性化 OS。

- 当前版本：**v1.0.1**（2026-12-21）
- 首个正式版本：v1.0.0（2026-12-21）
- 发布页：<https://github.com/Miusdy/OnyxOS/releases>
- 项目仓库：<https://github.com/Miusdy/OnyxOS>

## 设计理念

1. **小而可验证**：每个能力都带边界、错误语义与自动化测试；每批改动后跑单核/三核完整回归。
2. **自己的交互与工具**：不是把 xv6 原样打包，而是围绕日常使用与内核调试补齐命令、观测和诊断设施。
3. **默认干净，彩蛋可选**：默认镜像只包含系统与工具；娱乐玩法放在独立的 `fs-toys.img`，不打扰正常输出和回归。
4. **边界写清楚**：做不到、不承诺或需要单独立项的内容，在 README 的“已知限制”和开发手册里如实记录。

## 主要特性

- **内核与进程**：优先级调度与老化、写时复制（COW）fork、私有 `mmap` 按需分页与 COW 回收、信号与终端作业控制。
- **身份与权限**：PBKDF2 口令认证、root/alice/bob 账户、`login`/`passwd`、`chmod`/`chown`、`setuid`/`setgid`、`umask`、`O_EXCL`。
- **文件系统与 Shell**：目录与容量边界、`rename`/`mv`（含目录跨目录移动与 `..` 更新）、崩溃恢复用例、`pwd`/`cp`/`mv`、`$?`/`&&`/`||`/引号/变量/通配符、shebang 与 `/etc/rc`。
- **观测与诊断**：`ps`/`top`/`free`/`df`/`neofetch`、`trace`、内核不变式检查 `check`（含页表物理页引用审计）、采样剖析 `prof`、故障注入 `failctl`/`failtest`、panic 回溯与宿主符号化。
- **开发设施**：`tools/onyxfs.py`、`tools/symbolize.py`、DevLink（`make dev` + `onyxctl`，支持流式 `exec`）。
- **可选娱乐镜像**：`toy` 统一入口，包含 `fortune`、`postcard`、`maze`、`aquarium`、`life` 与 `selftest`；默认 `fs.img` 不包含 `toy`。

## 快速开始

### 从发行包直接运行（无需编译）

发行包 `onyxos-v1.0.1.tar.gz` 已包含源码、预编译内核与镜像、`run.sh` 和校验文件。解压后：

```sh
tar -xzf onyxos-v1.0.1.tar.gz
cd onyxos-v1.0.1
./run.sh              # 默认 CPUS=3，使用默认 fs.img
./run.sh 1            # 单核
IMG=fs-toys.img ./run.sh 1   # 启动含 toy 的可选娱乐镜像
```

需要本机安装 `qemu-system-riscv64`（≥ 7.2）。登录账户见 `README.md`：`root/root`、`alice/alice`、`bob/bob`。

### 从源码构建

需要 RISC-V GCC/binutils、GNU make、QEMU、Python 3、bc 与 clang-format（仅格式化检查需要）：

```sh
make qemu            # 构建内核与 fs.img 并启动
make fs-toys.img     # 可选娱乐镜像
make qemu-toys       # 用娱乐镜像启动
make test            # 完整回归（单核 + 三核）
make test-toys CPUS=1
make package         # 生成发行包到 dist/
```

更多用法见 [README.md](README.md) 与 [普通用户使用指南](USER_GUIDE.md)。

## 发行包内容

`make package` 从当前 `HEAD` 生成 `dist/onyxos-v<版本>.tar.gz`，包含：

- 完整源码（`kernel/`、`user/`、`common/`、`mkfs/`、`tools/`、`tests/`、`docs/`、`.github/` 等）；
- 预编译产物：`kernel/kernel`、`fs.img`、`fs-toys.img`；
- 运行脚本 `run.sh`、文档 `README.md`/`ABOUT.md`/`USER_GUIDE.md`/`CHANGELOG.md`/`docs/`；
- `VERSION`、`SHA256SUMS`（预编译产物校验和），压缩包旁另附 `.sha256` 文件。

## 验证与质量

- 宿主测试、阶段三认证、Shell、专用内核测试、`usertests`、崩溃恢复、DevLink 与 `toy` 测试均纳入 CI；
- GitHub Actions 在 Linux 上跑单核/三核完整回归与 `make test-toys`，在 macOS 上验证默认镜像与娱乐镜像构建；
- 当前 `v1.0.0`/`v1.0.1` 的验证记录见 [CHANGELOG.md](CHANGELOG.md) 与 [开发手册](docs/README.md)。

## 边界与非目标

- 运行环境为 QEMU virt（RISC-V 64 位），未在真实硬件验证；不提供生产级稳定性、安全隔离或 POSIX 兼容性保证。
- VFS/挂载、网络、用户线程、内存压力/swap、共享映射/写回/`mprotect`/可执行映射等方向级能力尚未实施，需要单独立项。
- 完整限制清单见 [README.md 的“已知限制”](README.md#已知限制)。

## 许可证与致谢

- 本项目代码以 MIT 许可证发布，见 [LICENSE](LICENSE)。
- 内核骨架来自 xv6-riscv，其许可证与版权声明见 [LICENSE.xv6](LICENSE.xv6)；感谢 MIT 的 Frans Kaashoek、Robert Morris、Russ Cox 等作者及 xv6 社区。
- 详细设计与批次验收记录见 [docs/README.md](docs/README.md)。
