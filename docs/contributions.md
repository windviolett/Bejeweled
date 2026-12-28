# 模块贡献与版本记录

项目仓库为 [windviolett/Bejeweled](https://github.com/windviolett/Bejeweled)。最终项目基于主分支 `89f0505` 整合。下表按项目实际分工归纳，提交作者和 PR 发起人可分别核查。

| 成员 | 贡献说明 | 可复核证据 | 现场举证 |
|---|---|---|---|
| A | 实现候选盘生成、坐标检查、按列保序下落和补珠接口 | [d6af481](https://github.com/windviolett/Bejeweled/commit/d6af481) · pommee | TC-03 的两轮完整棋盘和 TC-04 的四边测试 |
| B | 实现横竖扫描、交叉标记、消除队列、级联和合法走法检测 | [PR #4](https://github.com/windviolett/Bejeweled/pull/4) · marjayma665-rgb · `b118e62` | TC-02 的五个唯一坐标、TC-03 的两轮记录 |
| C | 负责控制器、摘要计分、步数结算、撤销调用、Windows 入口与模块联调 | [c288232](https://github.com/windviolett/Bejeweled/commit/c288232) · windviolett · [合并记录](https://github.com/windviolett/Bejeweled/commit/c127f8d) | 一手级联只扣一步，结算后可恢复上一手 |
| D | 负责 Win32 窗口、绘制、输入、动画、结算、离屏截图及界面回归 | [PR #5](https://github.com/windviolett/Bejeweled/pull/5) · foll-er 发起 · `33c069c`、`f912821`、`c5a696d` | 动画锁定、画面与模型同步、交互自检 |
| E | 编写测试用例，完成历史栈的保存、弹出、清空与单元测试 | [PR #6](https://github.com/windviolett/Bejeweled/pull/6) · StarX-rain · `28229df`、`87462d3` | TC-05 至 TC-08 及快照副本独立性 |

## 验收版变动

- 新增切面宝石、步数条和回合摘要反馈。两种演示共用课件初盘和正式程序入口。
- 用正式历史栈替换界面联调替身，补充最低测试集、真实整局回放、验收记录和答辩提纲。
- 上述变动属于最终整合阶段，单独记录。[基线版本记录](version-history.txt)保存此前的提交，[仓库历史](https://github.com/windviolett/Bejeweled/commits/main/)可核对最终提交。

## 提交前核对

课件第 2 页写明 3–4 人一组，需确认本组五人安排。请按真实信息登记姓名与学号。D 的 PR 发起人为 `foll-er`，相关三条 Git 提交作者均显示 `windviolett`，应以本人说明、PR 和代码变更交叉核实。此表没有代填互评分数。
