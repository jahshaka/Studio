---
name: jahshaka-world
description: Drive Jahshaka's World Modes — the low/medium/high/epic quality tiers, per-row overrides for HDR, bloom, ambient occlusion, shadows, GI, sky and planar reflections, plus the anti-aliasing profile (a method per output) and the post-chain tuning. Use when the user asks to make the scene faster or prettier, or asks about quality, anti-aliasing, shadows, GI or post-processing settings.
version: 1
---

# World Modes — the quality tier and its rows

Every scalability setting in a Jahshaka scene resolves through **one World
Mode**: `low`, `medium`, `high`, `epic`, or `custom`. Applying a mode writes
each row's tier value into the scene. Individual rows can be **pinned** on top
of the mode, and a pin survives mode switches until you drop it.

This is the layer above `world.fog` / `world.sky` / `world.shadows` (those are
in the `jahshaka-scene-building` skill) — same scene, different question:
*how expensive should it look?*

## Read before you write

```js
world.mode();       // "high" | "low" | "medium" | "epic" | "custom"
world.settings();   // every row, resolved
```

`world.settings()` returns one entry per row:

```js
{ ssao: { value: 0, valueId: "off", label: "Off",
          source: "mode", tierValue: 0, available: true }, ... }
```

- `source` — `"override"` (the user pinned it), `"mode"` (from the tier) or
  `"custom"` (no tier is applied).
- `valueId` is the spelling `world.override` takes; `value` is the raw number.
- **`available: false` means the renderer does not serve that row yet.** Say so
  instead of setting it and reporting success.

`world.modeTable()` is the registry itself — every row's id, label, group,
options, per-tier values and a cost note explaining what it actually costs.
Read it when the user asks "what would that do to performance?"; it is the same
text the World panel shows.

## Switching tiers

```js
world.mode({ mode: "high" });
```

Rows the user pinned are NOT overwritten by a mode switch — that is the whole
point of a pin. If a tier switch appears to do nothing to a setting, look for
`source: "override"` on that row.

## Pinning one row

```js
world.override({ id: "ssr", value: "hq" });
world.override({ id: "giMode", value: "vct" });
world.clearOverride({ id: "ssr" });    // back to the mode's value
world.clearOverrides();                // drop every pin, re-apply the mode
```

The rows, with their value spellings:

| group | id | values |
|---|---|---|
| Rendering | `aaDesktop` | `none`, `smaa`, `smaaSmoothed` (the author's: no tier writes it) |
| Rendering | `aaHeadset` | `none`, `smaa`, `smaaSmoothed` (the author's: no tier writes it) |
| Rendering | `hdr` | `on` / `off` |
| Rendering | `bloom` | `on` / `off` |
| Rendering | `ssao` | `off`, `half`, `full` |
| Rendering | `ssr` | `off`, `half`, `hq` |
| Rendering | `refractions` | `off`, `auto`, `on` |
| Shadows | `shadowResolution` | pixel sizes, or Auto |
| Shadows | `shadowFilter` | `auto`, `hard`, `soft`, `verysoft` |
| Global Illumination | `giMode` | `off`, `vct`, `vct_pcc_hybrid` |
| Global Illumination | `giQuality` | `low`, `medium`, `high` |
| Reflections | `planarBudget` | how many mirror planes may render |

Values may be given as the id spelling (`"smaa"`, `"vct"`, `"off"`) or as the raw
number. Always confirm with the returned row state rather than assuming.

## Two traps worth knowing

1. **The anti-aliasing is a method per output, its quality the tier's.**
   `world.setAntiAliasing({ desktop: "smaaSmoothed", headset: "none" })` picks the
   method of each output (`smaaSmoothed`: SMAA whose edges hold still while the
   view does); the World Mode decides SMAA's quality. SMAA does not
   reach the headset's eyes yet (its passes are not per eye).
2. **Bloom needs HDR.** It rides the HDR chain and does nothing without it.
3. **`ssr` only reflects what is ON SCREEN.** It fills the gap probes cannot —
   things that MOVE — but it fades out at the edges of the frame, on rough
   surfaces, and wherever a ray is occluded, handing those pixels back to the
   sky and the probes. It is a complement to `planarBudget` and the GI probes,
   never a replacement. It also costs a second traversal of the scene, so no
   tier below High enables it. With `ssr` on, alpha-BLENDED materials (Fade /
   Transparent, not Refractive) can shade the surface behind them with their
   own normal — leave `ssr` off in scenes built around translucent panes.

## Continuous tuning (not a tier row)

The post chain's on/off switches are World Mode rows; its dials are not:

```js
world.postFx({ exposureEv: 0.4, bloomThreshold: 1.2,
               ssaoPower: 1.5, ssaoRadius: 0.8 });   // returns the new state
```

The same verb carries the WORLD CAMERA's image block — the editor view's
development, and the default every camera inherits (a camera overrides a field
with `camera.postFx(id, {contrast: 1.2})`, and `null` goes back to inheriting):

```js
world.postFx({ contrast: 1.1, saturation: 0.9,        // 1 = neutral
               shadows: 0.5, highlights: -0.5,        // gains in stops on the darks / brights
               whiteTemperature: 5600, whiteTint: 0,  // kelvin; 6500 = neutral
               vignette: 0.3,
               filmSlope: 0.88, filmToe: 0.3, filmShoulder: 0.26,
               filmBlackClip: 0, filmWhiteClip: 0.04 });   // Unreal's filmic defaults
```

Planar reflections have their own read/write pair, where a budget of `-1` (or
`"auto"`) means "follow the World Mode":

```js
world.planarReflections();
world.setPlanarReflections({ budget: 2, resolution: 512, shadows: false });
```

The anti-aliasing profile has its own verbs, and the shadow resolution reports
the ACHIEVED value when the engine is live, not the requested one:

```js
world.antiAliasing();        // {desktop: "smaaSmoothed", headset: "smaa"} - the method per output
world.shadowResolution();    // 0 = Auto with no shadow caster yet
```

## Verify visually — the numbers are not the picture

Quality changes are exactly the kind of edit that looks fine in JSON and wrong
on screen. Render, then look:

```js
world.override({ id: "giMode", value: "vct" });
editor.frame(3);                       // GI needs frames to build
console.log(JSON.stringify(app.engineErrors()));
```

Then `screenshot({postFx: true})` (the default — it applies the chain, so the
image matches what the user sees). `postFx: false` renders neutrally, which is
how you tell a post-chain problem from a lighting one.

A row that refuses at the renderer shows up in `engineErrors`, never as a
script error — the `jahshaka-scene-building` skill's Debugging section has the
loop. Heavier tiers also cost SHADER COMPILATION on first use: in a scripted
run every frame waits for it; in the editor it runs in the background
(`app.asyncShaders()` says what is still building).
