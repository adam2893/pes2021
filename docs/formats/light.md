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
| `TppAtmosphere`, `TppSky` | place on earth, date, the way the stadium is turned, air; the sky | not yet |
| `SpotLight`, `PointLight`, `LightOccludeCube` | lamps and what shades them | not yet |
| `ReflectionProbe`, `GrShadowSettings`, `.atsh`, `.pcsp`, `.rpd` | mirror pictures, shadows, air and sky counted beforehand, parts for the indirect light | not yet |

## Which hour a match has (confirmed by reading the assembly)

0x14191C040 goes through the spans in the order of `timeSpans` and looks at the end of each name: `_day` and `_night` count for both seasons, `_day_s` and `_night_s` for summer, `_day_w` and
`_night_w` for winter; the last one that fits stays. No file of the game has a day by season; by night summer is between 17 and 19 o'clock and winter at 19 or 20. By day the spans are 12 to 16
o'clock, by stadium.

0x14191C800 then chooses for a match "by day", "by night" or at a given hour and minute (the last span that has begun). By night, and with a given hour where `timeAdvanceMode` is PROGRESSIVE,
it goes one span further when a number of the match's state is above 2 (probable: a later part of the match; its source is not read). The captured match by day may show this: its sun stands nearly where
the files have it at 16 o'clock, one span after the `_day` of 15 o'clock. Ours stays in the first span (placeholder PH-G2).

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

## The place of the sun (probable)

0x1419554B0 takes longitude, latitude, difference to GMT and date from `TppAtmosphere` and the hour from the span, and gives height and compass direction as any almanac does (0x141953B50; run in the
emulator for three stadiums, within 0.3 degrees of a calculation of our own). 0x1419543E0 turns it by `northAngle` n: with direction a, clockwise from north, and height h the sun stands at
(sin(a - n) cos h, sin h, -cos(a - n) cos h) in the axes of the stadium.

The captured sun stands 151.7 degrees round and 27.5 high. Counted for 16 o'clock at the 20 stadiums that share Barcelona's place and a north angle of 80: 151.7 and 28.0. The missing half degree and the
strength (the captured one needs 150,000 lux, the files of these stadiums say 30,000 to 100,000 at that hour) are not explained.
