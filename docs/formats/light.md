# The light of a stadium

Reader: `src/engine/scene/light.{h,cpp}`; drawing: `src/platform/sdl/screen_passes.{h,cpp}` and `SceneRenderer::finish`. Tests: `light_golden` (all stadiums; two tables against captures),
`scene_renderer` (the whole finish against a calculation of its own). Addresses are of the Windows program 1.01.00. Two captured pictures serve as measure: 183281, a match by day with sun,
and 142802, a repeated scene under floodlights.

`Asset/model/bg/<stadium>/light/#Win/light_<stadium>_{af,ar}.fpkd` holds one scene file (`docs/formats/fox2.md`): `af` in fine weather, `ar` in rain. Six stadiums have no `ar`
(st050, st063, st069, st070, st082, st084); ours then takes `af` (guess).

| Entity | What | Here |
|---|---|---|
| `TimeOfDay`, `TimeSpan` | hours the stadium has light for; their names say which is day and night | read |
| `TimeOfDaySettings` | one for all hours and one per span: sun, exposure, tone curve, colours, haze, brightness of screens and boards. Each group counts only where its `override…` switch is on | colours read |
| `ColorGrading` | tables of colours | the one for a match without a wide screen |
| `PesPluginSettings` | glow: from which brightness, how much | read |
| `TppAtmosphere` | place on earth, date, the way the stadium is turned, strength of the sun (`sunLux`); air | sun read; the air only through one captured match |
| `SpotLight` | lamps | read, except `lightArea`, `castShadow` and the way single things are shaded |
| `TimeOfDayObjectProxy` | what shows, or burns, only in some spans | read for lamps |
| `PointLight`, `LightOccluder`, `LightOccludeCube` | lamps to all sides; boxes inside which lamps count less | not yet |
| `TppSky`, `ReflectionProbe`, `.atsh`, `.pcsp`, `.rpd` | the sky, mirror pictures, air and sky counted beforehand, parts for the indirect light | not yet |

## Which hour a match has (confirmed by reading the assembly)

0x14191C040 goes through the spans in the order of `timeSpans` and looks at the end of each name: `_day` and `_night` count for both seasons, `_day_s` and `_night_s` for summer, `_day_w` and
`_night_w` for winter; the last one that fits stays. No file of the game has a day by season; by night summer is between 17 and 19 o'clock and winter at 19 or 20. By day the spans are 12 to 16
o'clock, by stadium.

0x14191C800 then chooses for a match "by day", "by night" or at a given hour and minute (the last span that has begun). By night, and with a given hour where `timeAdvanceMode` is PROGRESSIVE,
it goes one span further when a number of the match's state is above 2 (probable: a later part of the match; its source is not read). Both
captures ran in the span their stadium's names give; ours stays in it (placeholder PH-G2).

The hour for which the sun is counted is not the name of the span but `dateTimeHour` and `dateTimeMinute` of the span's own settings where `overrideDateTime` is on: 16:50 in `TimeSpan1600_day` of
st084.

## From light to the screen (confirmed: the original's programs, run with the captured numbers)

1. The picture of light, in units in which white is about 3, is made a quarter as large each way (`DownSampleColorQuarterSize`).
2. What is above `bloomBrightnessExtraction` (0.4) goes on, colour by colour (`TonemapBrightpass`).
3. Eight pairs of blurs (`blur_kawase`), each pair half a point plus one point wider than the last; after each pair the result is added to the glow (`blur_kawase_copy`) with an eighth of
   `bloomWeight` (0.3). In the first pair that weight also stands in both blurs, so that it counts three times. `bloomSize` (0.8) is not seen to be used.
4. `ColorCorrection_CubeLut` adds the glow, turns the light into the wide colours of BT.2020 on the scale of SMPTE ST 2084, with 1 as 100 candela, looks it up in a table of 33 x 33 x 33 colours,
   bends what is above 0.647 of that scale so that it ends below 0.653, and writes it with white at 300 candela in the colours of BT.709 to the power of 1/2.2.

The tables lie in the nested archive `Asset/model/bg/common.cpk` at `Asset/model/bg/common/lut/#windx11/lut_{s,h}_{day,evening,night,cloudy}_{game,demo}.ftex` (`s` for plain screens, `h` for screens
with a wide range). The captured tables are `lut_s_day_game` and `lut_s_night_demo`, without one differing number. The numbers of a film-like curve in the settings (`acesFilm…`) have no effect with a table.
Two stadiums name no table by day (st019 at 15 o'clock, st063); there ours keeps a plain curve. The program `ColorCorrection_DrawLut_Gen` probably makes one from the film-like numbers then.

## The sun (place confirmed, strength confirmed, colour from one capture)

0x1419554B0 takes longitude, latitude, difference to GMT and date from `TppAtmosphere` and the clock from the span. 0x141953890 and 0x141953580 are the almanac of Jensen and others, "A
Physically-Based Night Sky Model" (2001), with one difference: of the three slow turns of the earth's axis, the third is by 0.1118 a century about the axis to the spring point, where the paper has 0.01118 about
the axis of the earth. This moves the sun by up to 1.3 degrees in our years. It is the original's and ours does the same: run in the emulator for 300 random places and dates, 0x141953B50 and ours
differ by less than 0.0001 degrees. 0x1419543E0 turns the result by `northAngle` n: with direction a, clockwise from north, and height h the sun stands at (sin(a - n) cos h, sin h, -cos(a - n) cos h)
in the axes of the stadium.

The captured match by day ran in st084: every lamp and the brightness of its boards are those of that stadium. Its sun, 27.53 degrees high and 151.7 round, is ours for 16:50 on 20 August 2020. Its
strength, 150,000 lux, is `sunLux` of `TppAtmosphere`; the hour's own `sunLux` has no part in the direct light. Times pi, in thousands, and thinned by exp(-b d) with b = 0.0058, 0.0135, 0.0331 a
kilometre and d = 36.0 km it gives the captured colour. The original reads d from tables of the air; for other heights of the sun ours takes the way through air of one density (placeholder PH-G2).

## The lamps (confirmed on all 200 different lamps of both captures, to one in 100,000)

For a `SpotLight` with its place, turned and moved with everything it hangs on:

- it shines along its axis (0, -1, 0);
- its colour is `lumen` x `powerScale` / (2 pi (1 - cos(`umbraAngle` / 2))) x 0.6889179 x `color` x the colour of a glowing body at `temperature` (Kang and others 2002), divided by that for 6500 K. Where the number
  0.6889179 comes from is not known;
- at distance r it counts 1 / r^2 - r^2 / `outerRange`^4; within `innerRange` it does not grow further;
- between `penumbraAngle` and `umbraAngle` it fades, with `attenuationExponent` as a power;
- `lightSize` s softens its gloss as s / sqrt(s^2 + 4); `hasSpecular` off: no gloss at all.

A lamp burns when `enable` is on, `dimmer` is 0 and it stands in no `TimeOfDayObjectProxy`, or in one that belongs to the span of the match (the same for everything above it). Lamps with an `outerRange` above 80
go to the card six (or four) at a time by `SSLighting_MultiSpot6_NoShadow`, which has neither inner range nor exponent nor size; the others one by one by `SSLighting_Spot_NoShadow`. That the distance
decides is a guess from both captures.

Boxes named `LightOccluder` weaken lamps, for example at the benches (`LightOccluder` draws them into a picture the lamps' programs read). Ours has a white picture there (placeholder PH-G2).

## The passes (confirmed: programs, order and numbers of both captures)

1. What is solid goes into five pictures: colour, direction, matter, movement, light of its own. The light of the next steps is added to the last.
2. From all sides: `EnlightenPPPI`, with volumes counted beforehand. Ours has one value above and one below for day and for night, taken from the captures (placeholder PH-G2).
3. The lamps.
4. The sun with its shadows, `SSLighting_Sun_PrecomputeShadow`. What moves: three pictures of 1024 x 1024 that follow the camera, for 1 to 36, 36 to 68 and 68 to 128 m, each around the sphere that holds its
   part of the view; within 0.5 % of the captured sizes. What stands still: one picture of 4096 x 4096 of the whole stadium, softened by `VSM_Generate`, `VSM_HBlur`, `VSM_VBlur`, and drawn only once. By night
   this step falls away.
5. By night the shadows of whatever moves, on the pitch. Four lamps are taken for all of them, at (-60, 60, -50), (60, 60, -50), (-60, 60, 50) and (60, 60, 50) metres; `PlanarShadowNightOpaque` (and
   `...Rigid` for what has no bones) lays every model flat on the pitch away from each lamp, one colour channel for a lamp, where the darkest counts. A shadow is dark at the boots and fades with its length until
   it is gone at 5 m; how much a lamp counts at a place of the pitch stands in `Asset/model/bg/modelShadow/#windx11/light_factor.ftex` (the same bytes as in the captured match). `modelShadow_blur_X` softens the
   picture, and `ShadowCombiner1` multiplies light and gloss with 0.2 + 0.8 (1 - 2 x the sum of the four), only where the height is between -10 m and 1 mm. The same step lays the players' shadows on
   themselves, from a second picture of 2048 x 2048 that looks down at 45 degrees from behind the camera; ours leaves that out (placeholder PH-G2), because what decides its size is not found.
6. `DR_VolFog_TppTonemap_SpecShift` joins colour, light, gloss and haze. It reads the picture of colours through a view that undoes the curve of sRGB, though they were written without one. SDL's pictures
   have one format, so ours puts that step into the program when it is translated (`shader_translation.cpp`).
7. What shines by itself and what one can look through.

Everything is drawn with an exposure already multiplied in: 0.00584 by day and 0.00636 by night in the captures. The original finds it from the last picture (0x1416824A0), between 2^-10 and 2^-7; ours keeps the two
captured numbers (placeholder PH-G2).

Not built: shadows of the players on themselves by night, mirror light of the surroundings, soft shade in corners.

## Boards and screens (confirmed for boards, the large screens and one advert; the rule by names is probable)

Where the hour or all hours have `overrideModelIntensity` on, the number `SelfColorIntensity` of every material with the technique `pes3DFW_Constant_SRGB_Bill` is replaced: by `modelIntensityBillNormal` for
materials named `bill_led…`, by `modelIntensityTvBox` for `tv_…`, by `modelIntensityAd` for the others. Captured: 1100, 2000 and 3000 in st084. `modelIntensityBillMovie` belongs to boards that show a film
(6000 in the captured match at st002; ours shows no films yet). To what `modelIntensityTvLine` belongs is not known; it differs from `modelIntensityTvBox` in 9 of 268 settings.
