# Solunar Cove

Pebble watchface + plugin for Pebble Time 2 (`emery`) and Pebble Round 2 (`gabbro`). Source lives under `src/c/` (watchface C renderer), `src/pkjs/` (solunar / weather / Clay configuration), and `plugin.js` (Pebble plugin data provider); build with `npm install && pebble build` to produce `build/solunar-face.pbw`.

---

## English

Available on the RePebble store: [Solunar Cove](https://apps.repebble.com/solunar-cove_1327184ff95842c6a38a1fe3) (v0.1.36).

Solunar Cove turns real fishing science into a living pixel-art scene. Everything in the picture means something:

THE SCENE, ELEMENT BY ELEMENT
• The boat and the angler — that's you, out on the water. The boat rises and sinks with the real tide.
• The tide post on the left, marked with tick marks — the water level follows the moon's transit cycle: high tide covers the marks, low tide bares the post.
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

Tap the watch to open the detail page: today's Major and Minor windows, moonrise, moonset, transit, and air pressure with its 3-hour trend.

GOOD TO KNOW
Moon event times are approximations (±10 min). Weather refreshes every 30 minutes.

### Pebble Plugin Source (`fishing/activity`)

Starting in **v0.1.14**, Solunar Cove bundles a Pebble Plugin data source (`plugin.js`, `manifestVersion: 2`) inside the same `.pbw`, so other Pebble watchfaces, apps, and Index can subscribe to live solunar fishing data computed with the exact same formulas as the watchface.

- **Plugin UUID**: `dddc7dcb-fd9b-41d9-bac2-5a32b78af4e6`
- **Category**: `fishing`
- **Item**: `activity` (source `fishing/activity`)
- **Caller permissions**: `["Location"]`
- **Suggested refresh interval**: `900` seconds (15 min)
- **Instances**: single instance `instanceId: "current"` (user's current location)

| Property | Shapes | Example payload | Description |
| --- | --- | --- | --- |
| `name` | `shortText`, `longText` | `shortText: { text: "Solunar" }`, `longText: { text: "Solunar Cove" }` | Source display name |
| `score` | `numericValue`, `shortText` | `numericValue: { value: 78, min: 0, max: 100 }`, `shortText: { text: "78" }` | Solunar fishing activity score (0–100), identical to the watchface formula |
| `status` | `shortText`, `longText` | `shortText: { text: "Major" }`, `longText: { text: "Major (24m left)" }` | Current feeding period: `"Major"`, `"Minor"`, or `"Calm"` (`longText` includes remaining minutes when active) |
| `next_major` | `timestamp`, `shortText` | `timestamp: { value: 1796556840 }`, `shortText: { text: "19:34" }` | Next upcoming Major period start (epoch seconds UTC + local `HH:MM`; rolls over to tomorrow after today's last window; omitted if unavailable) |
| `next_minor` | `timestamp`, `shortText` | `timestamp: { value: 1796584440 }`, `shortText: { text: "03:14" }` | Next upcoming Minor period start (epoch seconds UTC + local `HH:MM`; rolls over to tomorrow after today's last window; omitted if unavailable) |
| `moon_illumination` | `numericValue`, `shortText` | `numericValue: { value: 84, unit: "%", min: 0, max: 100 }`, `shortText: { text: "84%" }` | Current moon illumination percentage (0–100%) |

Example consumer subscription (in another watchface's PKJS, with `Location` declared in `usesPermissions`):

```js
var sub = Pebble.subscribeToSource({
  category: 'fishing',
  item: 'activity',
  properties: ['score', 'status', 'next_major', 'next_minor', 'moon_illumination'],
  onData: function(envelope) {
    var inst = envelope.instances && envelope.instances[0];
    if (!inst) return;
    var p = inst.properties;
    console.log(
      'Score:', p.score && p.score.numericValue && p.score.numericValue.value,
      'Status:', p.status && p.status.shortText && p.status.shortText.text,
      'Next Major:', p.next_major && p.next_major.shortText && p.next_major.shortText.text
    );
  },
  onError: function(err) {
    console.log('fishing/activity error:', err.code, err.message);
  }
});
```

---

## 中文

已上架 RePebble 商店：[Solunar Cove](https://apps.repebble.com/solunar-cove_1327184ff95842c6a38a1fe3)（v0.1.36）。

Solunar Cove 把真实的钓鱼科学变成一幅会动的像素风景。画面里每个元素都有含义：

画面元素逐个讲
• 木舟和钓手——那就是出钓的你。整艘船随真实潮汐涨落浮沉。
• 左侧带刻度的潮位木桩——水位按月球中天周期变化：高潮淹没刻度，低潮露出整根桩。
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

敲击手表打开详情页：今日 Major/Minor 窗口、月升、月落、中天时刻，以及气压和它的 3 小时趋势。

说明
月球事件时刻为近似值（±10 分钟）。天气每 30 分钟刷新一次。

### Pebble 插件数据源（`fishing/activity`）

自 **v0.1.14** 起，Solunar Cove 采用官方「表盘 + 插件同包」模式内置 `plugin.js`（`manifestVersion: 2`），向其他 Pebble 表盘、应用和 Index 开放与本表盘同公式、同口径的鱼口数据。

- **插件 UUID**：`dddc7dcb-fd9b-41d9-bac2-5a32b78af4e6`
- **类别（category）**：`fishing`
- **条目（item）**：`activity`（数据源标识 `fishing/activity`）
- **调用方权限（callerPermissions）**：`["Location"]`
- **建议刷新周期（suggestedRefreshIntervalSec）**：`900` 秒（15 分钟）
- **实例**：单实例 `instanceId: "current"`（当前位置）

| 属性（Property） | 支持的 Shapes | 示例值 | 说明 |
| --- | --- | --- | --- |
| `name` | `shortText`, `longText` | `shortText: { text: "Solunar" }`, `longText: { text: "Solunar Cove" }` | 数据源名称 |
| `score` | `numericValue`, `shortText` | `numericValue: { value: 78, min: 0, max: 100 }`, `shortText: { text: "78" }` | 鱼口活跃度评分（0–100），与表盘公式完全一致 |
| `status` | `shortText`, `longText` | `shortText: { text: "Major" }`, `longText: { text: "Major (24m left)" }` | 当前时段状态：`Major` / `Minor` / `Calm`（活跃时 `longText` 附带剩余分钟） |
| `next_major` | `timestamp`, `shortText` | `timestamp: { value: 1796556840 }`, `shortText: { text: "19:34" }` | 下个 Major 开始时刻（UTC 秒级时间戳 + 本地 `HH:MM`；今日窗口已过时自动滚动到明日首个窗口；不可用时省略） |
| `next_minor` | `timestamp`, `shortText` | `timestamp: { value: 1796584440 }`, `shortText: { text: "03:14" }` | 下个 Minor 开始时刻（UTC 秒级时间戳 + 本地 `HH:MM`；今日窗口已过时自动滚动到明日首个窗口；不可用时省略） |
| `moon_illumination` | `numericValue`, `shortText` | `numericValue: { value: 84, unit: "%", min: 0, max: 100 }`, `shortText: { text: "84%" }` | 当前月相照亮百分比（0–100%） |

第三方消费端通过 `Pebble.subscribeToSource({ category: 'fishing', item: 'activity', ... })`（需在 `usesPermissions` 中声明 `Location`）即可接入，完整代码见上方英文示例。

---

## Animations / 动画演示

| Day · Major leap / 白天 · Major 鱼跃 | Night · lighthouse beam / 夜晚 · 灯塔光束 |
| :---: | :---: |
| ![Day · Major leap](screenshots/anim/01-day-clear-major-leap@2x.gif) | ![Night · lighthouse beam](screenshots/anim/02-night-clear-major-lighthouse@2x.gif) |

| Dusk fog / 黄昏雾 | Rain · Minor / 白天雨 · Minor |
| :---: | :---: |
| ![Dusk fog](screenshots/anim/03-dusk-fog-calm@2x.gif) | ![Rain · Minor](screenshots/anim/04-day-rain-minor@2x.gif) |

| Snow / 夜晚雪 | Thunderstorm / 夜晚雷暴 |
| :---: | :---: |
| ![Snow](screenshots/anim/05-night-snow-calm@2x.gif) | ![Thunderstorm](screenshots/anim/06-night-storm-calm@2x.gif) |

---

## Credits

The raise-to-wake detection in this watchface is adapted from [Raise to Wake](https://github.com/lucaboox/pebble-raise-to-wake) by Lucaboox (MIT License), which is itself based on [pebble_backlight](https://github.com/rajid/pebble_backlight) by rajid. Thank you to both authors for publishing their work. The original MIT license text is included in the source code.

---

**A Vibe Coding work, built entirely through AI agents.**

**Vibe Coding 作品，全程由 AI agent 构建。**
