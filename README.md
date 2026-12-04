# 宝石消消乐

数据结构综合实训项目。当前骨架用课件第 5 页的固定棋盘演示交换、下落补充、计分和撤销。

## 启动

在仓库根目录使用带 Tkinter 的 Python 3.11 或更高版本。Windows 上也可以用 `py` 替代 `python`。

```bash
python -m bejeweled
```

依次点击第 3 行第 3 列和第 4 行第 3 列。三个蓝宝石会被消除，得分变为 30，剩余步数变为 19。这一手之后演示结算，可以撤销或重开。

无窗口的演示检查适合验证环境和模块接线。

```bash
python -m bejeweled --smoke
```

## 小组开发

成员职责、接口和独立验收用例见[分工与接口](docs/team-work.md)。骨架使用固定初盘和示例匹配器，随机开局、任意棋盘匹配、多轮级联和动画由对应成员接续实现。

```bash
python -m unittest discover -s tests -v
```
