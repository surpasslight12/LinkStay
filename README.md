# linkstay — systemd 网络监控与自动关机服务

[![C23](https://img.shields.io/badge/C-23-blue.svg)](https://en.wikipedia.org/wiki/C23_(C_standard_revision))
[![systemd](https://img.shields.io/badge/systemd-native-green.svg)](https://systemd.io/)

**linkstay** 是一个 C23 编写的 Linux systemd 服务。它通过 raw ICMP socket
周期探测目标 IP，连续失败达到阈值后调用 `systemctl poweroff`。服务不提供
CLI，由 systemd 管理生命周期，配置来自内置默认值、unit 环境变量与
`/etc/linkstay.conf`。

- 回包超时固定 **3s**，探测间隔至少 **5s**；
- 启动后立即探测，**第一次探测结果丢弃**；
- 支持 IPv4/IPv6 字面量目标，不解析 DNS；
- 单进程、单线程、零堆分配，stripped 后约 **34 KiB**；
- 自带 systemd 沙箱、watchdog、通知与失败关机逻辑。

## 快速开始

前置条件：`make` 与支持 C23 的 GCC/Clang。运行完整检查还需要
`cppcheck`、`clang-tidy`、`shellcheck`、`python3`。

```bash
make               # 构建 bin/linkstay
make check         # 单元 + shell + lint + shellcheck + sanitizer
sudo make install  # 安装二进制、unit 与 /etc/linkstay.conf
sudo systemctl daemon-reload
sudo systemctl enable --now linkstay
```

| 内容 | 默认路径 |
|------|----------|
| 二进制 | `/usr/local/bin/linkstay` |
| systemd unit | `/etc/systemd/system/linkstay.service` |
| 配置 | `/etc/linkstay.conf` |

`make install` 替换 unit 中的 `@BINDIR@`/`@CONFIG_PATH@` 占位符并保留已有
配置；`make uninstall` 删除二进制和 unit，同样保留 `/etc/linkstay.conf`。
`systemd/linkstay.service` 是安装模板，不要直接复制到
`/etc/systemd/system/`。

常用操作：

```bash
systemctl status --no-pager linkstay
journalctl -fu linkstay
sudo systemctl restart linkstay
sudo systemctl disable --now linkstay
```

## 配置

unit 先设置默认 `Environment=`，随后通过
`EnvironmentFile=-/etc/linkstay.conf` 读取可选覆盖。服务接受的
`LINKSTAY_*` 变量如下：

| 变量 | 代码默认 | unit 默认 | 说明 |
|------|----------|-----------|------|
| `LINKSTAY_TARGET` | `1.1.1.1` | `1.1.1.1` | 目标 IP 字面量 |
| `LINKSTAY_INTERVAL` | `10s` | `10s` | 探测间隔，`s`/`ms` 后缀，最小 `5s` |
| `LINKSTAY_THRESHOLD` | `5` | `5` | 连续失败次数阈值 |
| `LINKSTAY_POWEROFF` | `false` | `true` | `true` 真实关机，`false` dry-run |
| `LINKSTAY_LOG_LEVEL` | `info` | `info` | `silent`/`error`/`warn`/`info`/`debug` |

“代码默认”用于直接运行或测试；“unit 默认”是安装后的生产配置。

- 回包超时固定为 `3s`，不可配置；间隔最小 `5s`，因此不会重叠探测。
- `LINKSTAY_INTERVAL` 只接受小写 `s`/`ms` 后缀；裸数字、前导 `+` 和大小写
  变体都会被拒绝。
- `LINKSTAY_POWEROFF=true` 还要求 `/usr/bin/systemctl` 与
  `/run/systemd/system` 可用。
- 默认安装会真实关机；调试或测试时请显式设置
  `LINKSTAY_POWEROFF=false`。

`/etc/linkstay.conf` 支持取消注释后覆盖；也可以使用 systemd drop-in：

```bash
sudo systemctl edit linkstay
# [Service]
# Environment="LINKSTAY_TARGET=192.168.1.1"
# Environment="LINKSTAY_POWEROFF=false"
sudo systemctl daemon-reload
sudo systemctl restart linkstay
```

## 行为

1. 启动后立即发送 `READY=1`，并立即发出第一次探测；`WatchdogSec` 独立运行。
2. **第一次探测结果被丢弃**：无论成功、超时还是网络级发送失败，都不计入
   统计、失败计数或阈值。
3. 从第二次探测开始正常计数：
   - 3s 内无匹配回包 → 失败；
   - 内核拒绝发送（如 `ENETUNREACH`、`ENOBUFS`）→ 失败；
   - 收到匹配回包 → 成功并清零连续失败计数。
4. 连续失败达到 `LINKSTAY_THRESHOLD`：
   - `poweroff=false`：记录 dry-run 日志并退出 `0`；
   - `poweroff=true`：调用 `/usr/bin/systemctl --no-block poweroff`；观察
     子进程最多 1s，超时则终止并回收，失败时保持失败计数继续监控。
5. socket 权限、socket 参数或 event loop 等致命错误以退出码 `1` 退出，由
   `Restart=on-failure` 重启。

## 运行要求

- 必须由 systemd 启动：`NOTIFY_SOCKET` 缺失或不可连接时立即失败。
- raw ICMP 需要 root 或 `CAP_NET_RAW`；unit 以 root 运行并只保留
  `CAP_NET_RAW`。
- 仅支持 Linux；目标只接受 IPv4/IPv6 字面量。
- 测试需要 `python3` 作为 NOTIFY_SOCKET 接收器；实网用例还需要
  `CAP_NET_RAW` 或用户+网络命名空间。

## 日志与信号

stdin 为 `/dev/null`，stdout 被丢弃，日志只写 stderr 并由 journald 收集；
每行只有 `[LEVEL] message`，没有时间戳。

| 信号 | 行为 |
|------|------|
| `SIGTERM` | 发送 `STOPPING=1`，输出最终统计并退出 `0` |
| `SIGINT` | 同 `SIGTERM` |
| `SIGUSR1` | 立即输出当前统计，不中断监控 |

## systemd 沙箱

`systemd/linkstay.service` 使用 `Type=notify`、`WatchdogSec=30`、
`User=root` + `CapabilityBoundingSet=CAP_NET_RAW`、`NoNewPrivileges=true`、
`ProtectSystem=strict`、`ProtectHome=true`、`PrivateTmp=true`、`UMask=0077`、
`MemoryDenyWriteExecute=true`、内核/时钟/主机名/控制组保护、
`RestrictAddressFamilies`、`SystemCallFilter` 以及 `MemoryMax`/`TasksMax`
限制。

## 测试

```bash
make unit-test      # 152 项单元断言
make test           # 单元 + shell（35 项通过、1 项实网跳过）
make check          # test + lint + shellcheck + sanitize-test
```

完整套件（含实网用例，62 项通过）需要在用户+网络命名空间中运行：

```bash
unshare -Urn --map-root-user bash -c \
  'ip link set lo up; LINKSTAY_TEST_LIVE=1 LINKSTAY_TEST_UNREACHABLE_TARGET=203.0.113.1 make test'
```

完整套件覆盖首次探测丢弃、固定 3s 超时、5s 最小间隔、IPv4/IPv6、信号、
watchdog 与 dry-run 阈值行为。

## 项目结构

```
Makefile                   构建、测试、lint、sanitize、安装
README.md                  使用说明
.github/copilot-instructions.md  工程契约
src/
  base.*                   基础类型、时钟、错误、格式化
  log.*                    journald 风格 stderr 日志
  addr.*                   IPv4/IPv6 字面量解析
  config.*                 环境配置、目标解析与校验
  action.*                 systemctl 关机动作与子进程管理
  loop.*                   poll/timer/signalfd 事件循环
  icmp.*                   raw ICMP 收发与 BPF
  notify.*                 sd_notify 通道
  stats.*                  探测统计
  app.c                    进程入口、探测生命周期与策略
systemd/
  linkstay.service         unit 模板
  linkstay.conf            配置示例
tests/
  unit.c                   单元测试
  run_tests.sh             shell 套件入口
  notify_receiver.py       NOTIFY_SOCKET 接收器
  lib.sh                   断言与进程辅助
  config.sh                配置与启动用例
  live.sh                  实网 ICMP 与阈值用例
  notify.sh                NOTIFY 协议用例
```

## 排障

出现 `Start request repeated too quickly` 时，先看第一条失败日志：

```bash
systemctl status --no-pager linkstay
journalctl -u linkstay -b --no-pager -n 100
systemctl cat linkstay
```

| 现象 | 处理 |
|------|------|
| `Invalid value for LINKSTAY_INTERVAL` | 使用 `s`/`ms` 后缀且不小于 `5s`，例如 `10s` |
| `ExecStart` 缺失或路径错误 | 执行 `sudo make install && sudo systemctl daemon-reload` |
| `Neither a valid executable name nor an absolute path: BINDIR@/linkstay` | unit 模板未替换；执行 `sudo make install`（不要直接复制模板） |
| `Cannot create ICMP socket ... Operation not permitted` | 检查容器权限或 `CAP_NET_RAW` |
| `NOTIFY_SOCKET` 缺失/不可连接 | 通过 systemd 启动，不要直接运行二进制 |
| `poweroff requires a systemd host` | 确认 `/usr/bin/systemctl` 与 `/run/systemd/system`，或改为 dry-run |

修改 unit 后执行 `sudo systemctl daemon-reload`；若服务已被启动限流，
执行 `sudo systemctl reset-failed linkstay` 后再启动。

## 工程契约

不变量、模块边界、命名规范、测试基线与改动流程记录在
[.github/copilot-instructions.md](.github/copilot-instructions.md)。修改代码前
请先阅读该文件。
