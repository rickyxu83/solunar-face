# Solunar Cove

Pebble watchface for Pebble Time 2 (`emery`) and Pebble Round 2 (`gabbro`). Source lives under `src/c/` (watchface C renderer) and `src/pkjs/` (solunar / weather / Clay configuration); build with `npm install && pebble build` to produce `build/solunar-face.pbw`.

---

## English

PREVIEW — first public release.

Solunar Cove turns real fishing science into a living pixel-art scene. Everything in the picture means something:

THE SCENE, ELEMENT BY ELEMENT
• The boat and the angler — that's you, out on the water. The boat rises and sinks with the real tide.
• The tide post on the left, marked H / M / L — the water level follows the moon's transit cycle: high tide covers the marks, low tide bares the post.
• The lighthouse — stands watch by day. At dusk, at night and in the rain it lights up and casts its beam across the cove.
• The boat lantern — lights automatically at dusk, at night and in bad weather.
• The big golden fish leaping clear of the water — a Major feeding period is on! The rod bends, and the angler gets a "!".
• Fish rising to the surface, ripples spreading around the hook — a Minor feeding period.
• Fish sunk to the bottom among the weed, the angler asleep (Zzz) — calm. Save your casts.
• The sky — dawn, day, dusk and night follow the real sunrise and sunset where you are, and the moon in the sky is drawn in its true phase.
• Clouds and rain — live weather via Open-Meteo: overcast skies and pixel rain when that's what's outside.
• Below the surface — an aquarium cross-section: sunbeams by day, moonbeams by night, swaying weed, a sandy bed.
• The bottom bar — a 24-hour bite timeline (gold = Major, green = Minor, red = now), the current period status, sunrise / sunset, moon illumination, and the activity score as stars.

THE SCIENCE
Major periods centre on the moon's transits (about ±1 hour), Minor periods on moonrise and moonset (about ±45 minutes). The activity score weighs the moon phase (best near new and full moon), period overlaps and twilight. Sun, moon and tide figures are computed from your phone's location; the moon phase works anywhere, no location needed.

Choose your own key or gesture for the detail page in Settings: today's Major and Minor windows, moonrise, moonset, transit, and air pressure with its 3-hour trend.

PREVIEW STATUS
An early release shared for feedback — the art and features will keep evolving. Moon event times are approximations (±10 min). Weather refreshes every 30 minutes.

---

## 中文

预览版 —— 首个公开发布。

Solunar Cove 把真实的钓鱼科学变成一幅会动的像素风景。画面里每个元素都有含义：

画面元素逐个讲
• 木舟和钓手——那就是出钓的你。整艘船随真实潮汐涨落浮沉。
• 左侧刻着 H / M / L 的潮位木桩——水位按月球中天周期变化：高潮淹没刻度，低潮露出整根桩。
• 灯塔——白天静立守望；黄昏、夜晚和雨天自动点亮，向海湾投出光束。
• 船头提灯——黄昏、夜晚和坏天气时自动亮起暖光。
• 跃出水面的金色大鱼——Major 暴口期到了！鱼竿弯弓，钓手头顶弹出「！」。
• 鱼群上浮贴近水面、鱼钩周围荡开涟漪——Minor 小口期。
• 鱼沉到水底海草间、钓手打起瞌睡（Zzz）——平静期，省点力气。
• 天空——黎明、白天、黄昏、夜晚按你所在地的真实日出日落切换；天上的月亮画的是真实月相形状。
• 云和雨——Open-Meteo 实时天气：外面阴天它就阴天，外面下雨它就落像素雨。
• 水面之下——一个水族箱剖面：白天有阳光束，夜里有月光束，还有摇曳的海草和沙床。
• 底部状态栏——24 小时鱼口时间轴（金=Major、绿=Minor、红=当前时刻）、当前时段状态、日出/日落、月球照亮比例，以及星级活跃度评分。

背后的科学
Major 时段以月球中天为中心（约 ±1 小时），Minor 时段在月升、月落前后（约 ±45 分钟）。活跃度评分综合月相（朔望月前后最佳）、时段重叠和晨昏时段。太阳、月亮与潮位数据由手机定位真算；月相不需要定位也能算。

在设置页里自选打开详情页的按键或手势：今日 Major/Minor 窗口、月升、月落、中天时刻，以及气压和它的 3 小时趋势。

预览版说明
早期版本，先发出来听反馈——画面和功能会继续进化。月球事件时刻为近似值（±10 分钟）。天气每 30 分钟刷新一次。
