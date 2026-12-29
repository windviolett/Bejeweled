# 宝石消消乐

在 6×6 棋盘上交换相邻宝石。横向或纵向连成至少三颗即可消除，每颗 10 分，每局 20 步。一次交换触发多轮消除也只扣一步。程序由 C++17、Win32 和 GDI+ 实现，无需外部素材。

## 运行与演示

[下载完整项目 ZIP](https://github.com/windviolett/Bejeweled/archive/refs/heads/main.zip)，解压后打开 [bin](bin) 目录。Windows x64 可直接双击 `bejeweled.exe` 随机开局，无需安装开发工具。

双击 `01-demo.cmd` 演示单轮消除，双击 `02-cascade.cmd` 演示连续消除。也可以在程序所在目录使用下面的命令。演示模式重开时恢复固定初盘和前六颗补珠，之后随机补珠。撤销仅恢复游戏状态，不倒回补珠序列。需要复现首手时请按 R。

窗口会按系统缩放和屏幕可用空间调整初始大小。可以拖动边框或双击标题栏最大化，棋盘和按钮会保持原比例并居中。

| 启动命令 | 第一步 | 应看到的结果 |
|---|---|---|
| `bejeweled.exe --demo` | 在第 3 列交换第 3、4 行 | 三颗蓝宝石消除，30 分、19 步 |
| `bejeweled.exe --cascade` | 同上 | 先消蓝，再消红，累计 60 分、19 步 |

单击宝石后再点相邻格交换，重复点击取消。Ctrl+Z 撤销，R 重开，F2 显示字母和零基坐标。空格在空闲时切换速度，在动画中跳过当前手。结算后仍可用 Ctrl+Z 回到上一手。

<img src="shots/11-lesson.png" alt="课件初盘" width="340"> <img src="shots/13-cascade.png" alt="两轮级联后" width="340">

## 从源码构建

在 Visual Studio x64 开发者终端中使用 CMake 3.20 以上版本和 Ninja。Windows 默认目标包含正式程序。

```powershell
cmake -S . -B build/accept -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DBUILD_TESTING=ON -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
cmake --build build/accept
ctest --test-dir build/accept --output-on-failure
.\build\accept\bejeweled.exe --cascade
```

## 验收资料

- [项目设计与复杂度](docs/project-design.md) · [项目管理与分工](docs/team-work.md) · [界面设计](docs/gameview-design.md)
- [八项验收结果](docs/test-cases.md) · [自动化原始记录](docs/acceptance-log.txt) · [界面初版测试记录](docs/test-record.md)
- [两页答辩速查 PDF](output/pdf/宝石消消乐-答辩速查.pdf) · [演示流程与答辩问题](docs/defense.md) · [贡献与提交证据](docs/contributions.md)

`shots/01` 至 `10` 来自独立界面驱动，`11` 至 `13` 来自五模块联调。可在仓库根目录执行 `build\accept\gameview_demo.exe --shot shots` 和 `build\accept\game_view_integration_tests.exe --capture` 重新生成。
