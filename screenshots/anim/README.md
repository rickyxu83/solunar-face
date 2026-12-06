# Solunar Cove — Animated GIF Captures / 动画 GIF 截取

Captured on the **emery** (Pebble Time 2, 200×228) emulator from the stock
`build/solunar-face-v0.1.13.pbw` (SHA-256 `5a5231af…d996d40`). The gaze pose
(accelerometer `gravity-z`, z ≤ -580 mg viewing hysteresis) was held for the
whole session, so the animation ran at its native **1 fps** exactly as on
wrist. Every GIF is **10 frames / 10 s** at the native 1 fps (delay 100/cs),
frame order identical to what the watch displayed — no speed-up, no synthetic
frames. `@2x` files are 2× nearest-neighbour up-scales (400×456) for viewing
on phones; un-suffixed files are the native resolution.

Scene data injected offline with the repo's own solunar module for
lat 31.30 / lng 120.58, date 2026-12-06 (sunrise 06:43, sunset 16:56,
Major1 08:29–10:29, Major2 20:53–22:53, Minor2 14:00–15:30, score 39).

| File | Time of day / 时段 | Weather / 天气 | Solunar state / 状态 | Highlights |
|------|--------------------|----------------|----------------------|------------|
| `01-day-clear-major-leap.gif` | Day 09:30 / 白天 | Clear / 晴 | **Major** (59 min left) | Trophy fish leaps with splash, bent rod, `!` bubble — the hero shot |
| `02-night-clear-major-lighthouse.gif` | Night 21:30 / 夜晚 | Clear / 晴 | **Major** (83 min left) | Rotating lighthouse beam over moonlit water + night Major leap |
| `03-dusk-fog-calm.gif` | Dusk 16:55 / 黄昏 | Fog / 雾 | Calm (`Next bite 20:53`) | 3-plane Bayer-dithered fog banks, ghosted lighthouse, muted dusk palette |
| `04-day-rain-minor.gif` | Day 14:30 / 白天 | Rain / 雨 | **Minor** (60 min left) | Falling rain streaks, rain clouds, bobber & drifting fish |
| `05-night-snow-calm.gif` | Night 19:00 / 夜晚 | Snow / 雪 | Calm (`Next bite 20:53`) | Snowflakes drifting down, lighthouse beam, sleeping angler `Zzz` |
| `06-night-storm-calm.gif` | Night 23:15 / 夜晚 | Thunderstorm / 雷暴 | Calm (`Calm… Zzz`) | Storm-dark sky, heavy rain, flashing lighthouse storm beam |

Coverage: day ✔ night ✔ dusk ✔ · weather: clear, rain, snow, fog, thunderstorm
(4+ kinds) ✔ · includes all mandated scenes (day Major leap, night clear
lighthouse beam, dusk fog, rain, snow) plus a bonus night thunderstorm.

## Capture notes / 截取说明

- Emulator frames grabbed at ~0.47 s cadence (finer than the 1 fps tick, so
  every displayed frame is covered), consecutive duplicates removed, first 10
  distinct in-order frames kept → GIF sequence == real playback order.
- The companion-JS weather pushes (plugin subscription partial dicts) were
  isolated by running a private QEMU instance with pypkjs down, so no frame
  was clobbered mid-capture; every scene's weather/time/state was verified
  visually frame by frame.
