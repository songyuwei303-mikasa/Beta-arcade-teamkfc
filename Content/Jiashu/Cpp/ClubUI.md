# Tic-Tac Club 菜单与设置

2027-01-01 · UE 5.7 · 打开 `/Game/Jiashu/Levels/L_Main`，PIE 玩家数为 1。两名玩家共用同一个视口。

## 先试玩

- 没有手柄时，P1 用 WASD、空格、Esc，P2 用方向键、Enter 或小键盘 0、Delete。顺序为移动、确认、返回。连接手柄时沿用设备分配顺序，以屏幕提示为准。鼠标可悬停、点击、拖动滑块。
- 主菜单、设置、弹窗和结算共用一个选择。P1 移动后，P2 可以确认当前项。两席同时按同方向只走一步，反方向停止连移。两席的角色控制和挑战输入各自独立。
- **Local Game** 中向左选小恶魔，向右选天使。已被选的角色不能重复认领。两人都选好后各按一次确认，准备的一侧亮灯，双灯亮后开局。返回键依次取消自己的准备、释放选角、回到菜单。用鼠标可以先点角色，或点中间玩家牌按棋盘默认外观分配，点下方玩家牌准备。点击已选角色可取消。点击左上角 Back 直接回菜单。
- **Online Room** 显示模糊背景与开发中提示。确认、返回或点击 Got it 关闭。本地版本没有网络连接。
- **Minigames** 默认双人练习，P1 左边小恶魔，P2 右边天使。左右循环浏览，各自确认即可启动，可同时玩同一款或两款不同的游戏。上下选中底部模式按钮后确认，或鼠标直接点击切换单人。单人默认天使，哪个席位确认就由谁控制，鼠标点击按 P1 处理。游戏运行时保留原来的禁止自行退出规则，另一席可继续选游戏。两席卸载完成后可切模式或返回。练习结果显示在各自卡片下方，不参与棋盘占格、胜负和分数纪录。
- **Settings** 在标签栏用左右切换、下移或确认进入内容区域，向上回到标签栏，返回键退出设置。Game 可开关操作提示。Display 可切换窗口、无边框和全屏，PIE 仅预览，独立运行生效。Audio 的主音量、音效为 0 到 10，支持拖动、点左右箭头或方向输入。音效仅覆盖引擎的 SFX Sound Class 及其子类。共用编辑器音频设备时不改编辑器混音。
- **Input** 显示两套键盘的动作、上、返回、左、下、右。点按方块或选中后确认，再按新键。冲突会提示重试。Esc、手柄返回或 Cancel 取消。Reset keyboard 恢复两套默认值。键盘 2 的小键盘 0 只在确认仍绑定 Enter 时作为额外确认。图中的 F 和数字 1 可自行绑定。键盘 1/2 是键位方案，连接手柄后与 P1/P2 席位未必一一对应。手柄沿用项目映射。
- **Exit game** 先询问确认，默认选 Stay，确认 Exit 才调用蓝图退出。结算保留 Rematch 与 Main menu，重赛沿用本局外观。

## 改布局和美术

打开 `/Game/Jiashu/UI/WBP_MainMenu` 的 Designer，展开 `ClubRoot → FitScreen → DesignBounds → ClubScreen`。设计尺寸 1600 × 900，外层等比缩放。背景 `ClubWall` 使用 `T_ClubWall`，可直接换 Image 的 Brush。角色在墙绘上，亮灯、遮罩和玩家卡是独立控件。切换器 `ClubPages` 的 Active Widget Index 可预览下表页面，运行时由控制器管理。

| 索引 | 页面 | 修改位置 |
| --- | --- | --- |
| 0 | Home | 选中 `MenuStack` 调 Canvas Panel Slot 的 Position X 即可整体移动标题和五个按钮。初始 X=543，宽 514。只移动选项时多选五个 `BTN_*`，保留 `TitleMark`。换边时注意避开墙上的角色。 |
| 1 | Local | `RoleAnchor0/1` 是两张未选牌的位置，`RoleAnchor2/3` 是左、右选中位置。运行时读取它们的 Render Transform → Translation。左右角色命中区为 `RoleHit0/1`，与 `Shade0/1`、`Spotlight0/1` 一起对齐新画面。 |
| 2 | Practice | `Picker0/1` 包含前一款、当前游戏、后一款及控制提示。单人复用左侧面板并居中。Class Defaults → Club 中的 Angel On Left In Practice 可交换双人练习的默认角色。 |
| 3 | Options | 选中 `SettingsPages` 切换 0 游戏、1 显示、2 音效、3 输入。移动设置行时同步移动对应的 WindowRow、MasterRow、EffectsRow 悬停区与高亮层。 |

- `Dialog` 和 `CaptureOverlay` 在 Designer 默认折叠。可临时切成 Visible 预览，运行时会按交互显示。结算样式在 `WBP_Results`。
- `ArcadeClubButton` 的 Command 与 Item 决定行为和导航序号。移动时保留两项，选中颜色在 Focus Color、常态颜色在 Rest Color，主菜单高亮缩放在 Class Defaults → Club → Highlight Scale。各项文字、字体、圆角、背景、尺寸均可在 UMG 修改。可在蓝图实现 On Club Page Changed 添加表现。
- **保留控件名和旧事件**。旧版折叠的 Canvas 中 `BTN_StartGame`、`BTN_QuitGame` 仍负责发出原蓝图事件，实际显示的入口为 `BTN_LocalGame`、`BTN_ExitGame`。不要单独给它们再绑一次开局或退出。动态标签内容由 C++ 刷新，改文案时看 `ArcadeClubPages.cpp`。当前数字占位名 Game3、DA_Game8 分别显示为 Coin Run、Block Drop。将相应 Definition 的 DisplayName 改成正式名称即可覆盖。

## 接口与回归

- `BP_ArcadeUIManager`、`WBP_RootUI.WS_Pages` 和 `AArcadeBoardRound` 仍负责对局流程。所有菜单子页留在 MainMenu。两人就绪后调用 SetAngelSeat 并经 StartRequested 开局。原有 Playing、Ending、Results、三连等待和小游戏输入恢复逻辑照常工作。角色外观见 [BoardMovement.md](BoardMovement.md)。
- 普通列表继承 `UArcadeMenuWidget`。WBP_MainMenu 的父类为 `UArcadeClubMenu`，蓝图 PrepareForDisplay 经 SetNavigationButtons 重置主页面。不要另建 LocalPlayer，或在 Tick 重绑接收者。测试输入仍用 `L_TestingLevel`。
- `AArcadeBoardRound.GetPracticeGames` 按已放置格子的池和 `AdditionalPracticeGames` 合并，按地图去重。当前 8 个池内游戏加 DA_Sheep。StartPractice(Seat, Game, bFullscreen) 复用原宿主、会话和画中画。IsPracticing 持续到卸载完成，OnPracticeFinished 返回 Seat、Result、Error。双人窗口居中于各自半屏，不触发棋盘避让镜头。对局池不受额外练习游戏影响。
- `UArcadeInputSubsystem` 的 GetBinding / BeginRebind 接受 Layout 0 或 1，Slot 按 0 确认、1 上、2 左、3 下、4 右、5 返回编号。IsRebinding、GetRebindMessage、CancelRebind、ResetBindings 用于提示和恢复。配置写入用户 GameUserSettings.ini 的 Arcade.Keyboard 段。控制提示和音量由 `UArcadeClubSettings` 管理，离开设置时写入 Arcade.Club 段，窗口模式交给引擎保存。
- 修改后完整构建 UE 5.7 Editor，运行编辑器 `Arcade.`。真实地图测试分别用全新 `-game /Game/Jiashu/Levels/L_Main -RenderOffscreen` 运行 `Arcade.UI.MenuRuntime`、`Arcade.UI.PracticeCatalogRuntime`、`Arcade.Practice.Runtime`、`Arcade.Board.CellRuntime` 和 `Arcade.Minigame.PresentationRuntime`。验收时逐项核对测试报告中的状态和警告。菜单与练习测试会注入抽象输入或广播按钮事件，并由测试结束会话。不能代替真实键鼠、手柄、音频、实际窗口切换或通关验收。

## 2027-01-01 验证记录

UE 5.7 的 Editor 和 Win64 游戏目标均通过 Development 编译。18 项编辑器测试和上述 5 项独立进程离屏测试全部通过，覆盖两人共用选中项、同时确认防误触、选角开局、设置改键、三连结算、重赛、双实例画面和 9 款练习游戏的启动与返回。本机报告在 `Saved/Automation/Club*Final/index.json`，运行截图在 `Saved/Screenshots/MenuRuntime.png` 和 `Club_*.png`。本次未重新打包。

其中两项测试带有小游戏资源警告。躲车关卡 `BP_DCCharacter` 的 `CharacterMesh0` 未设置骨骼网格，查询插槽时出现 4 次警告。羊群练习中有 2 次 `Bp_Gamesheep_sheep` 因生成位置碰撞未生成，次数随位置变化。本次保留这两款小游戏的原有资产。
