# 安装、升级与恢复

> 此源码仅经过构建测试，未经实机测试，请勿刷入设备。
> Build-tested only; not tested on real hardware. Do not flash.
>
> 上面两行是上游的原话。本页的步骤来自**一台** 12 GB + 256 GB 平板的真实安装，构建脚本把当时手动做的事收在一起；还没有人在第二台 Mac 或第二台平板上从头走过一遍。

[准备](#准备) · [在 Mac 上构建](#在-mac-上构建) · [写入平板](#写入平板) · [第一次启动](#第一次启动) · [每次开机](#每次开机) · [账户和密码](#账户和密码) · [升级](#升级) · [出错时](#出错时) · [回到安卓](#回到安卓)

## 准备

**平板**：小米平板 6 Pro（`liuqin`，23046RP50C），**12 GB 内存 + 256 GB 存储**，已解锁 Bootloader，电量 50% 以上。

- 别的内存或容量现在不能用：内存布局和 `userdata` 分区的大小写在配置里（`board.toml`），写入前会核对。
- 屏幕有两种。华星屏（`mdss_dsi_m81_42_02_0b`）是试过的；天马屏（`mdss_dsi_m81_36_02_0a`）要用另一份触摸固件，没有试过。有 root 时可以这样看：`adb shell su -c 'cat /proc/cmdline /proc/bootconfig' | tr ' ' '\n' | grep m81`。

**电脑**：Apple 芯片的 Mac，装有完整的 Xcode（只有命令行工具不够），约 120 GB 可用空间，一根能传数据的 USB-C 线。以后每次开机都要用它。

**下载量**：Apple 的系统文件约 14 GB，编译工具约 2 GB，另有源码。

**会丢什么**：`userdata` 分区会被整个重写，平板上的照片、应用和文件全部消失。请先备份，并准备好机型对应的小米线刷包，以便回到安卓。其他分区都不写。

## 在 Mac 上构建

所有东西都放在一个文件夹里，下面用 `~/mipad`。先选好 Xcode（`xcode-select -p` 应显示 Xcode 里的路径，不是 `/Library/Developer/CommandLineTools`），然后：

```sh
mkdir -p ~/mipad && cd ~/mipad
git clone -b wifi-full-stack https://github.com/fangjiejiee/xiaomi-pad-6pro-2-macos source
cd source
```

一步一步运行，每一步最后都会显示 `STEP … DONE`；没有显示就是没成功，不要往下做。中断了可以重跑同一步。

| 命令 | 做什么 |
| --- | --- |
| `scripts/build-mac.sh tools` | 把编译工具装进 `~/mipad/tools`，不动系统里的东西 |
| `scripts/build-mac.sh sources` | 取 UniXNU 和 uefi-sheng 的固定版本 |
| `scripts/build-mac.sh images` | 从 Apple 下载 macOS 27.3（26C5035r）的系统文件并解密，约 14 GB |
| `scripts/build-mac.sh account` | 做平板的账户，默认是 `admin` / `admin`；想自己定就用 `account custom`。会问**这台 Mac** 的管理员密码，请在“终端”里自己运行 |
| `scripts/build-mac.sh driver` | 编译显卡驱动 |
| `scripts/build-mac.sh boot first-install data-reset=1` | 做**首次安装镜像** `first-start/boot-first-install.img`，只能用一次 |
| `scripts/build-mac.sh boot daily` | 做日常启动镜像 `first-start/boot-daily.img` |
| `scripts/build-mac.sh system` | 做系统镜像 `first-start/userdata-root.simg`，约 17 GB |

天马屏在两条 `boot` 命令后面都加上 `touch-fw=1`。

> `seed-backup/` 里是账户和这台平板的编号，**请一直留着，以后升级要用同一份**。`first-start/` 和 `seed-backup/` 含有 Apple 的文件和你的密码，不要发给别人，也不要上传。

## 写入平板

关机后按住 **音量下 + 电源** 进入 fastboot，用数据线接上 Mac。以下命令都在 `~/mipad` 里运行。

先只读不写，三项都对上才继续：

```sh
cd ~/mipad; F=tools/platform-tools/fastboot
$F getvar product                    # product: liuqin
$F getvar unlocked                   # unlocked: yes
$F getvar partition-size:userdata    # partition-size:userdata: 0x383DDFB000
```

分区大小不一样，说明不是 256 GB 的版本，或者分区改过：**停下来，不要写**。

确认已经备份后，写入系统。这一步会清除平板上的全部数据，分 20 多段写，试过的那次用了约 7 分钟，每一段都应该显示 `OKAY`：

```sh
$F flash userdata first-start/userdata-root.simg
```

不要写 `boot`、`dtbo`、`vbmeta` 或任何别的分区，也不要切换 A/B 槽。

## 第一次启动

平板还在 fastboot 里，用首次安装镜像启动。它只在内存里运行，不写启动分区：

```sh
$F boot first-start/boot-first-install.img
```

屏幕先滚动文字，一两分钟后进入桌面。看到桌面并能操作以后，长按电源键关机，再进一次 fastboot，改用日常镜像：

```sh
$F boot first-start/boot-daily.img
```

> `boot-first-install.img` 每启动一次就**重建一次用户数据**。第一次用完请删掉它：`rm first-start/boot-first-install.img`。

进桌面后先做三件事：

1. 改掉默认密码，见[账户和密码](#账户和密码)。
2. 系统设置 → 通用 → 软件更新，关掉自动更新。系统不能在线更新。
3. 不要长时间大音量播放声音：扬声器没有保护。

## 每次开机

macOS 不写启动分区，所以每次开机都要经过 Mac：平板进 fastboot（关机后按住音量下 + 电源），接上数据线，运行

```sh
cd ~/mipad && tools/platform-tools/fastboot boot first-start/boot-daily.img
```

- 平时合上盖子或按电源键让它睡眠，不要关机。
- 在 macOS 里选“重新启动”，或者系统崩溃，平板会进安卓的 recovery。那里会提示清除数据：**千万不要选清除数据**，macOS 就在那个分区里。选重启，再按住音量下进 fastboot。

## 账户和密码

默认账户是 `admin`，密码也是 `admin`，它是管理员，开机自动登录。谁都知道这个密码，请在装好后马上改；改之前不要打开“远程登录”。

**想开机停在登录页**（像普通的 Mac 那样先输密码）：系统设置 → 用户与群组 → “自动以此身份登录” → 关闭，下次开机生效。

**改密码**，两种方法选一种：

- 系统设置 → 用户与群组 → 点账户右边的 ⓘ → 更改密码。钥匙串的密码会一起改，推荐用这个。
- 在“终端”里运行 `passwd`，输入旧密码 `admin`，再输两遍新密码（输入时不显示）。然后运行 `security set-keychain-password`，把钥匙串的密码也改成一样的。

**改完以后不再自动登录**是正常的：自动登录用的还是旧密码。想继续自动登录，到系统设置 → 用户与群组 → “自动以此身份登录”重新选一次账户。系统要以容易还原的形式保存这个密码，请不要用别处也在用的密码。（这一项还没有在平板上试过。）

**改账户名**：

- 只改显示的名字：系统设置 → 用户与群组，按住 Control 点账户 → 高级选项 → 全名。
- 换一个账户：先新建一个**管理员**，退出登录，确认新账户能登录，再删掉 `admin`。旧账户的个人文件夹会一起删掉，请先把文件移走；自动登录要重新设置。

也可以在构建时就不用默认账户：第一次运行 `account` 时改成 `scripts/build-mac.sh account custom`。

忘了密码只能重装，没有别的办法找回。升级镜像不会把密码改回 `admin`。

## 升级

升级只换启动镜像，平板上的文件、设置、账户和密码都不动。

```sh
cd ~/mipad/source && git pull
scripts/build-mac.sh sources
scripts/build-mac.sh driver
scripts/build-mac.sh boot daily-2        # 换个新名字，旧镜像留着当退路
```

平板保存好文件、关机、进 fastboot，再启动 `first-start/boot-daily-2.img`。新镜像不好用，就用旧镜像再启动。

- **不要**加 `data-reset=1`，**不要**再写 `userdata`：两样都会清空用户数据。
- `seed-backup/` 必须是安装时的那一份。
- 更新历史里写明换了 macOS 版本的，不能这样升级，要按说明重装。

## 出错时

| 看到什么 | 怎么办 |
| --- | --- |
| `fastboot devices` 没有显示 | 换一根能传数据的线，直接插 Mac，确认平板停在 fastboot 画面 |
| 一直滚动文字，不进桌面 | 拍下屏幕，长按电源键关机，换上一个能用的镜像启动 |
| 触摸左右颠倒 | 触摸固件和屏幕不匹配，重新构建时加上或去掉 `touch-fw=1` |
| 进了 recovery | 选重启并按住音量下进 fastboot；**不要清除数据** |
| 某一步没有显示 `STEP … DONE` | 看它最后几行；重跑这一步。磁盘写满是常见原因 |

启动日志会经 USB 传到 Mac，报告问题前先开着它再启动：

```sh
cd ~/mipad && tools/env/bin/python3 source/scripts/liuqin-usb-log.py --output start.log --seconds 600
```

日志里有附近的网络名和蓝牙设备，公开之前请先删掉。

## 回到安卓

安卓的系统分区和启动分区都没有改过，只有用户数据没有了。按理在小米 recovery 里清除数据就能回到安卓，**这条路没有试过**；保险的做法是用对应机型的线刷包，并确认线刷脚本不会重新上锁 Bootloader。回到安卓以后，macOS 和里面的文件就都没有了。
