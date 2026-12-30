# rayman2-pc-sdl: plan

This fork turns the finished byte-matching decompilation
([rayman2-pc-decomp](https://github.com/Torisutan/rayman2-pc-decomp)) into a portable, maintainable
game engine: Windows and Linux today; macOS, PSP, Wii U and the first Xbox later. You need your own
copy of the game data. None is included.

This page says what holds today: the rules, how each part is built, and what is open. How it got there,
step by step with every measurement, is in [history/PLAN_full.md](history/PLAN_full.md) (until
25.12.2026); code comments that name a step (V1c, L1, 4.3c3, "Phase 5 step 8", ...) mean the section of
that file with the same title. Milestones: [ROADMAP.md](ROADMAP.md).

## Rules

1. **Keep the original engine structure:** the module split (`GAM`, `GLI`, `SND`, `MMG`, ...), the
   function and global names, the file layout and the data structures. Deviate only when there is no
   other way, with a comment at the place and a row in [DEVIATIONS.md](DEVIATIONS.md).
2. **The fork goes its own way.** The decompilation is finished and no longer merged (24.12.2026); the
   last common state is the tag `pre-cleanup`. The code need not match the retail bytes any more.
3. **One concern per commit.** A bug fix carries `FIX(BUGS.md#n)` and a row in [BUGS.md](BUGS.md).
4. **Measure before and after.** The regression run stays identical, except where a change intends a
   difference; then the commit says which.
5. **Write in the original engine's style:** names (module prefix, `ul`, `p_st`, `fn_v`, ...), `/* */`
   comments, `#endif /* NAME */`.
6. **The game plays as the original.** Everything the fork adds can be switched off in Port Options or
   `ubi.ini`.

## Platform macros

The code compiles for every target with few switches; what a target lacks is supplied by a file of
its own, not by conditions in the engine.

| Macro | Set | Meaning |
|---|---|---|
| `WIN32`, `LINUX` | by target | only in the headers that choose between the two (`GAM/GAM_system.h`, ...) |
| `WIN64` | 64-bit Windows | beside `WIN32` |
| `WIDE_POINTERS` | 64-bit targets | the original's data or allocator units hold a pointer |
| `RAYMAN2_WIDE_LEVELS` | 64-bit always; 32-bit option | "64-bit data", below |
| `RAYMAN2_DREAMCAST_LEVELS` | option | "Dreamcast loading", below |
| `USE_GLI_VK` | option | the Vulkan driver beside the OpenGL one |
| `RAYMAN2_MODERN` | 64-bit with Vulkan | "Modern renderer", below |
| `USE_PROFILER` | option | "Performance", below |
| `RAYMAN2_REGRESS` | option, on | the regression harness; does nothing while no scenario is set |

A console adds its target macro and `GAMECONSOLE`, the original's name for the group.

**Platform glue.** Shared code calls names the module owns, never a system API, and no name of a system
API is redefined. What differs by system lives in `GAM/Specif/PC_System.c` and `LNX_System.c`, one file
per system behind `GAM/GAM_system.h`; what SDL gives is called directly from the module's `sdl_*.c`. The
headers `LDR/Specif/u_types.h`, `u_files.h` and `u_script.h` declare the types and C runtime functions
the engine expects, on every system with the behaviour of the Microsoft C runtime (file names without
regard to case, `rand`, `sprintf`, `qsort`).

**Backend library:** SDL3 on Windows, Linux, macOS and PSP; SDL2 on Wii U.

## Arithmetic

The original was compiled for the x87, which keeps intermediate results wider than `float`. Where the game
depends on it, the C computes in `double` and rounds where the original stored. One recording of the
32-bit Windows build is the reference for every target: the game state of all 75 parts (menu, scenarios,
70 levels) is the same on each. Only the number of draw calls differs, by design, between the loaders.

## 64-bit data

The level files hold 32-bit pointers and the structures of a 32-bit program. Widened at load
(decided 01.12.2026): `MMG/SNA_wide.c` reads the file and its relocation tables, and one loader per kind
of structure, in the module that owns it (`*/Specif/Wide*.c`), builds the native object field by field,
as the original's console versions load theirs. Always used on 64-bit targets. On 32-bit x86 an option;
the 32-bit form stays because PSP, Wii U and the first Xbox need the original's loader.
Inventory of what depends on size and byte order: [history/PORTABILITY.md](history/PORTABILITY.md) (20.12.2026).

## Display

- **Widescreen:** the 3D view widens (Hor+), the 2D keeps its 4:3 layout in the centre, the in-game
  counters move to the corners of the screen.
- **High resolutions**, borderless full screen, and a loading screen that waits for the display at most
  every 100 ms.
- **Display: frame rate decoupled from game logic:** the logic runs in steps of 1/60 s, the picture at
  the display's rate. Between two steps the drawn positions, the camera and the animations are blended;
  the logic never sees the blended values.

## Performance

Rule: the same picture and the same game with less work per frame. `USE_PROFILER` builds send the
original's `PRF` chronos to the Tracy profiler. Run-time speed decides open questions of form.

## OpenGL driver

`GliGL3vf.dll/`, OpenGL 3.3 core, linked into the program: the standard renderer, close to the original's
Direct3D 6 picture. What both drivers use is in `GliShared/`. The shaders are files, compiled into the
driver.

## Vulkan renderer

`GliVKvf.dll/`, Vulkan 1.3, built in with `R2_GLI_VK`. Done: the same picture as OpenGL (VK0), transform
and lighting on the GPU with the original's formulas (VK1), anisotropy, anti-aliasing and render scale (VK3).
Both renderers draw the original's look and nothing else (28.12.2026). Open: the modern renderer below, physics
of drawn particles and debris (VKP), a render thread (VK2: it would save about 0.2 ms a frame).

**Changing the renderer while the game runs:** a table of entry points per driver
(`GLI/Specif/GLI_Drivers.c`); the game closes the old one, replaces the window, starts the new one and
uploads the textures again.

## Modern renderer

A second path beside the original one, Vulkan and 64-bit only, never mixed into it: its own scene feed, frame,
lights, shadows, materials and image. The extras once built onto the original path (per-pixel lighting, scenery and
moving lights, shadows, ambient occlusion, global illumination, HDR, bloom) were removed from it on 28.12.2026; the
tag `pre-original` has them, with the measured lum colours and the test for fill lights, which the new path can use.
A path traced renderer comes after it.

**Where it lives.** Two parts. What reads the engine is in the engine, beside the draw it follows: the scene feed
`SCT/SctScene.c`. The renderer is a module of its own, `GliModern/`, linked into 64-bit builds with Vulkan
(`RAYMAN2_MODERN`). It is no third driver: it uses the Vulkan driver's device, uploads, elements and textures, because
the driver draws the HUD and the menus on top in the same frame.

**The scene feed.** Before the sectors are sent, a list of every object the draw could send, seen or not: the
superobject as its stable id, the level of detail, the matrix it is drawn with (between two steps with High FPS) and
the driver's elements. With each come its matrix, shape and the camera of the previous draw, or the mark that there is
none (first seen, another object, a jump, a camera cut, a restarted clock). Each element of triangles has its material
as a value (`GLI/MatScene.c`): the texture its animation shows now, scrolling, colours, transparency with the actor's
distance fade, blending, culling side. The lights of the active sectors are in the scene once each; each object has the
ones the original gives it and the colours its points start from, each sector its fog and far plane. Sprites are
rectangles in the world: the objects' come with the walk, the particles and the sky from the draw, which moves them only
then. Lens flares are left out (no level shows one). The feed walks as the original's draw does, without the culling,
and never writes to the engine. On with the renderer. `R2_SCENE_REPORT=FILE` in the environment
turns it on without it and checks it: whatever the draw sends is looked up in the feed, one line per level and 50 draws.

**The frame.** Built so far, on with Port Options "Modern graphics" (`ModernGraphics` in `ubi.ini`; `R2_MODERN=1` or `0` in the
environment goes first): the hand-over and the triangles
(`GLM_scene.c`) with their textures, start colours, fog, morphs and the wave effect, drawn into the module's own image; the sky after the solid ones, where nothing covers it; then the see-through ones with the sprites, particles and
tints, sorted one by one as the original's list and drawn at once. The objects' lights are the original's formulas, summed per pixel, all in
camera space; three differences are meant. Where the original cuts a triangle at the view's edges it mixes the colours in
whole steps and loses up to 7 of 255 at every cut, so large see-through surfaces come out darker and thinner (Ball,
Whale_05); this renderer's are exact. And the original lights a mirrored part (a left hand made from the right one) with
a parallel light from the mirrored direction, this renderer from the light's. And fog starts and ends at its distance, not at
the next corner (30.12.2026; `R2_FOG=0` in the environment: at the corners): it is even along the depth, so each pixel only
limits it. Seen where triangles are large: the sky of Ile_10, the water of Nave_15, up to 9 of 255 in a picture's mean;
nothing measurable in time. The pause menu's background is the
driver's, drawn before the hand-over and copied under the world. The passes are a fixed list (`GLM_pass.c`): that copy
where there is one, the scene, the output into the driver's target. The game still walks and sends the main view as always, so its state and
the animations' clocks stay the same; the Vulkan driver only withholds those draws. When the world is complete (sectors,
particles, sky, the pause menu's background, which lies behind the world; `fn_vDisplayAll`, before the counters) the driver
ends its rendering, the module draws the scene and then its finished picture into the view's clip window (the cinema bars
are what lies outside it), and the driver goes on in the same command buffer with HUD, menus and full screen tints. The
driver's rendering starts with its first draw and keeps the clear and the bars until then, so the module's pass usually
comes first and clears the target itself: ending a pass and going on with it cost an Intel UHD 0.3 ms a frame.
- Passes in one fixed list with the images each reads and writes; the barriers come from that list. No general graph
  compiler: about ten passes are planned. `R2_VK_PASSTIMES=FILE` in the environment writes each pass's time.
- The scene's image holds the colours as the screen shows them, and the see-through surfaces are mixed in them: rain,
  water, fire and glows are made for the original's mixing. Mixed in linear light (tried 29.12.2026) rain became thick
  bars, water hid what is under it and fire lost its yellow. New light is added up linear in the shaders and turned back
  before it is written; a pass that needs linear values, such as bloom, converts when it reads.
- The format is a packed 32-bit float, so values above white are kept: full screen memory traffic is what a slow graphics chip pays for (an
  almost empty 1080p frame costs an MX130 0.73 ms), and 16-bit float costs it 0.35 ms more, an Intel UHD 0.15. Depth 32-bit float (the original's are 8 and 16 bits, and stay the driver's own). Its colour steps
  (blue 5 bits a power of two) are not visible, on average a quarter of 1 in 255 off; noise over them did not help.
- Textures in one array indexed by the material. Objects, materials and lights in buffers written once a frame, so a
  draw binds only its element's vertices. Objects outside the clip window are left out by their bounding sphere, the
  rest drawn front to back, those with holes in their texture after the others.
- The scenery keeps its start colours, the level's light stored per point; moving lights light it per pixel. Summing the map's lights per
  pixel in place of the stored colours was tried (29.12.2026): they are placed for the points, so between them hard circles and black patches
  show, and a frame of Learn_30 cost an MX130 122 ms instead of 1.5. So a pixel has few lights, and no clusters are needed.
- No depth pass before the scene (tried 29.12.2026): the solid objects are drawn front to back and a pixel is cheap, so it made most
  frames up to 0.09 ms slower on an MX130 and an Intel UHD.
- Shadows (`GLM_shadow.c`; in the environment `R2_SHADOW_MAP` 0: none, 1: shows the map; `R2_SHADOW_MAX`: fewer): 32 tiles of 256 pixels in one
  2048 x 1024 depth image, given to the played actor and then to the largest on the screen. An actor has a tile for each of the four strongest lamps
  that shine down on it steeply enough (its sector's map, moving ones), filled by its bounding sphere as the lamp sees it, and one from above
  for what they are short of half the light. Most map lights are painting ones (lit by distance alone); their place gives the direction. The scenery and
  other actors lose the lamp's share AT THE ACTOR, one number a shadow: a share per point brought hard edges (the trial with the lamps per pixel).
  Every share goes to 0 before its lamp or actor is left out, so nothing jumps and no frame needs the one before (a light turned from lamp to lamp
  over time went infinitely far on its way to "above", and the tile's floats lost the actor). A shadow fades out over five radii, for no
  scenery stops it yet, and falls only on sides that face the light. It is drawn over the finished opaque triangles: those it may reach once more, at
  the same depth, inside its rectangle of the screen, the picture times what is left. Asked in the scene's own shader instead, every pixel paid
  for it: 3.5 ms more on an MX130 with the shadows in a storage buffer, 1.0 in a uniform buffer; now 0.2 to 0.8 (Intel UHD 0.4 to 1.0), with
  nearly all its arithmetic at the corners. The edge is soft, wider the farther behind the actor: four compared samples in tiles of 256
  cost what one in 512 did. The original's round shadow is not in the feed: Modern never draws it.
  Only solid parts throw one. Whale_05 has beams of light and sheets that are actors up to 160 units wide: nothing of them is in the map, but five empty
  shadows went over the whole screen, 40 % of the scene's time on the Intel UHD (30.12.2026).
- The scenery throws no shadow on the actors (measured 29.12.2026, the first 300 frames of 70 levels, the world's collision geometry): walls stand between an actor and
  most of the light the original gives it, for half of the played ones 84 % or more. It shines through them on purpose; with real shade they would be nearly black.
  Of the levels where the played actor has a shadow lamp (27), the lamp is mostly behind a wall in 5; it lights the floor there all the same, so
  the shadow's direction is right.
- Glows (`GLM_glow.c`; `R2_GLOW` 0: none, 2: the sprites only): each sprite whose picture is added to what is behind it gives light, its texture's mean colour (taken at
  the upload) times its area. Sparks come in hundreds, so their power is gathered on a grid of 5 units fixed in the world, by shares that
  change evenly as they move. Joining near sprites into one light instead jumped by up to 37 % from frame to frame, now 5. At most 32 are left,
  the weakest fade out first. The pass "glow" (`GLM_Glow.frag`) sums them once a frame on a grid before the camera, 48 x 27 points in 24 slices, as tiles
  of one small picture, with the way the light goes in a second; a pixel reads four values, however many lights. AMD card: 0.03 to 0.07 ms more, MX130 and
  Intel UHD 1.0 to 1.5, nearly all of it the four reads at every pixel (half the grid's points: 0.1 less). Summed per pixel, even with a list for each tile
  of the picture, an MX130 paid 1.6 to 5.5 ms. Objects that no glow reaches have pipelines without it. They throw no shadows: tried
  as lamps of the actors' shadows (29.12.2026), at most 0.08 % of a picture's pixels changed; most are too near the actor or too low. Beams, flames and
  splashes of lava are triangles; their textures are known by name (the table below), and they give light the same way, each triangle halved until no side
  is longer than a cell of the grid, so a beam lights along all its length. In a picture of them (Seat_11) that costs what glows cost anywhere, MX130 0.9 ms,
  Intel UHD 1.2, where sprites glow already (Bast_22) nothing more. A beam's pieces are put together in lumps once, in its own space, and stay so while it
  moves or flickers (up to 1.5 times as wide): halved again every frame, 40 beams in Whale_05 were 7000 pieces and 0.9 ms of the processor's time, and
  the grid's 256 corners were full, so what came last in the scene gave no light. Now 1024, and only those that reach into the picture are worked out.
  Both together (30.12.2026, Intel UHD, against Original): graphics card 4.9 -> 2.7 times, processor 2.2 -> 1.0 times, no difference to be seen.
- Metal, water and wet stone shine (`R2_SHINE=0` in the environment: nothing does): `vk_tex.c` knows them by the texture's name, the scene's shader adds the
  reflection of the glows and of the object's lamps that have a direction, coloured by the texture on metal, half as strong and in the light's colour on the others. The scenery's
  stored light has no direction and lamps that light by distance alone have none either, so both leave no highlight. Where a glow comes from many ways at once
  its reflection fades: it would follow the camera. Other surfaces pay nothing but the question.
- Light the scenery throws back on actors: worth building (measured 30.12.2026 above the floors of all sectors, fixed lamps against the scenery's stored colours; nothing hides
  anything in it, and texture colours are left out). Both are about as bright (medians 0.23 and 0.19 of full), but an actor's darkest side gets 0.10 from the lamps where the scenery on that
  side has 0.20, and in 26 of 68 levels more than half of the places leave a side black. The colour differs visibly in half of the places, most in Vulca, Bast_22, Boat and
  ile_10. So it is added as a weak fill from the side it comes from, on actors only; the lamps stay as they are.
  Built in `GLM_bounce.c` (`R2_BOUNCE=0` in the environment: none), without a baked grid or a file: a sector's faces are gathered once into lumps (6-unit cells, six sides, stored
  colour times the texture's mean), an actor's sum over the lumps within 40 units is one light per colour with a way it comes from, taken by the normal in the vertex shader. 2.5 times
  what one throw back gives: once is hardly seen. A sector new in the scene fades in over 32 frames, one that leaves keeps its lumps until a cut. Only a lump's own back hides it.
- Soft sprites (30.12.2026; `R2_SOFT=0` in the environment: none): a sprite that faces the camera fades over the last quarter of its half size, at most 0.5 units, before what is behind it.
  Not the ones without a depth test or drawn in front. In frames that have such sprites the blended triangles get a rendering of their own that reads the scene's depth (with samples: the first
  one's, resolved). Twice the way took the bright middle out of large glows. Nothing measurable on the MX130,
  0.7 to 0.85 ms on the Intel UHD. Seen seldom, then clearly
  (the explosions in Vulca_10).
- Water's shore (30.12.2026; `R2_WATER=0` in the environment: none): see-through water fades over its last 0.4 units of depth. The depth is the height between the surface and what is
  behind it, from the scene's depth and the world's up in camera space. Only level water seen from above: a fall lies close to its rock and would vanish. Surface kind `C_lVKSurfaceWater`,
  by texture name; it shines as wet things do. The water without blending (`cine_eau2`, `marais_eau4`) shows no ground, so nothing changes there.
  Costs up to 0.25 ms on the MX130 and 0.4 to 0.8 ms on the Intel UHD (Learn_30, Whale_05, Jail_10).
- Lights are read as uniforms (30.12.2026): out of the storage buffer an MX130 took much longer where one lit surface fills the picture (the water of Nave_15, 5 lights:
  5.7 to 4.1 ms a frame; Intel UHD 14.8 to 12.3; Learn_30 as before). A light over the whole picture still costs it 0.45 ms.
- Bloom and tone map (30.12.2026, `GLM_bloom.c`, `GLM_Tone.frag`; `R2_BLOOM=0`, `R2_TONEMAP=0` in the environment: none): what is brighter than white, which only added colours and
  reflections can be, spreads around it, added in linear light. A quarter of the size, halved step by step and widened again. The tone map bends each channel alone from 0.9 on; with the hue
  kept, as before 28.12.2026, the white middle of sparks and beams became a flat blue. Time a frame: MX130 0.3 to 0.5 ms, Intel UHD 0.9: most of it for reading the scene once more, the small
  steps nearly nothing, the rest for the read at every pixel. So a frame in which nothing can be above white leaves it out.
- Anti-aliasing and render scale under Modern (30.12.2026, 1920x1080). With more than one sample a cut out texture (leaves, nets) gives the share of the pixel inside the cut as
  sample coverage (`GLM_Scene.frag` `C_bCoverage`): before, only the triangles' edges were smoothed. It costs nothing measurable. Modern's GPU ms a frame, Learn_30 / Water_10:

  | Samples, scale | MX130 | Intel UHD |
  |---|---|---|
  | 1, 100 % | 3.6 / 2.4 | 6.1 / 6.0 |
  | 2, 100 % | 5.7 / 4.4 | 10.3 / 10.4 |
  | 4, 100 % | 5.6 / 4.4 | 16.0 / 12.8 |
  | 8, 100 % | 7.0 / 5.6 | 21.7 / 21.4 |
  | 1, 150 % | 8.4 / 6.2 | 14.7 / 13.2 |
  | 4, 150 % | 12.3 / 9.8 | 33.8 / 28.8 |

  So 4 samples fit 60 pictures a second on the MX130 with room, on the Intel UHD hardly.
- Settings (30.12.2026, Port Options "Modern graphics"): `ModernShadows`, `ModernGlows`, `ModernBloom` in `ubi.ini`, asked for at each frame. Quality is no setting of its own: a press writes
  the values below, and what it shows is read off them (Custom: none of these). Modern's GPU ms a frame in Learn_30, 1920x1080:

  | Quality | Shadows | Glows, bloom | Anisotropy | Scale | Samples | MX130 | Intel UHD |
  |---|---|---|---|---|---|---|---|
  | Low | on | off | 1 | 100 % | 1 | 2.0 | 3.5 |
  | Medium (default) | on | on | 1 | 100 % | 1 | 3.5 | 6.1 |
  | High | on | on | 8 | 100 % | 4 | 5.4 | 15.4 |
  | Ultra | on | on | 16 | 150 % | 8 | 15.7 | 55 |

  Shadows stay on in Low: they cost little, and without one a jump's end is hard to see (Modern never draws the original's round shadow).
- Motion vectors (30.12.2026, `GLM_motion.c`; nothing uses them yet but the test switch `R2_MOTION` 1 to 3): what stands still from the depth and both cameras in one step, what
  moved by itself drawn once more over it with an exact depth test. Sprites and see-through triangles have the motion of what is behind them. Without MSAA only.
- Water mirrors nothing (built and measured 30.12.2026: the scene's picture at half size, 12 steps along the reflection's way through the depth, a weak share that grows towards
  the horizon): it looked right in Whale_05, was hardly to be seen in Learn_30, and cost 0.5 to 2.3 ms a frame on the MX130 and about 6 on the Intel UHD in Whale_05. Fewer steps or
  only the flattest angles did not bring it near 0.5. An option for strong cards, if at all.
- No ambient occlusion (built and measured 30.12.2026: half size, 8 places a point, from the depth of the opaque triangles): 1.6 to 2.1 ms a frame more on the MX130, 5 to 6 on the
  Intel UHD, and hardly to be seen (0.01 to 0.2 of 255 in the mean of six levels): the scenery's stored colours have their dark corners, the actors their shadows.
- Lava and acid give no light of their own (measured 29.12.2026, the 15 levels that have some): the original lights them already, the scenery in its stored
  colours, the actors by the lamps of their sector. An actor 1.5 above the lava of Earth, Helic and Plum gets a red of 0.7 to 1.2 (1 is full), above the acid of
  Cask_30 and Morb_00 three quarters of its light are green; more would count it twice. Without such lamps are Boat01, a few small patches in a blue light,
  and backdrops or single pools (Rhop_10, Bast_20, Bast_22).
- Kinds of surface by texture name (survey of 29.12.2026: every element of the 70 levels, and which texture each pixel shows at the start and 5 seconds
  later; each name looked at as a picture, the large ones in their scene). The engine has no such mark, so a kind is found by the name when the
  texture is uploaded. Area: of one element, median / largest, in square units; share: of the picture, mean over all levels.

  | Kind | Names (`_txy`, `.tga` left out) | Levels | Elements | Area | Share |
  |---|---|---|---|---|---|
  | beam | `faisc_mort`, `faisc2`, `faisc2_tourelle`, `faisc2_tourelle_bleu`, `laser_map03` | 11 | 54 | 47 / 1309 | 0.28 % |
  | beam's end | `faisc_centre*` | 8 | 29 | 1 / 17 | 0.01 % |
  | flame | `flamp_*`, `boule_de_feu*`, `flash1` (as triangles; as sprites they glow already) | 8 | 67 | 14 / 382 | 0.03 % |
  | lava | `temple_terre_laclave*`, `temple_terre_lave`, `grotte_lavetest*` | 11 | 233 | 854 / 135947 | 1.08 % |
  | lava splash | `plouf_lave*` | 4 | 20 | 68 / 1653 | 0.01 % |
  | acid | `mor_likid*` | 4 | 29 | 537 / 17401 | 0.03 % |
  | water | `eau_eau`, `eau_moove*`, `eau_morf`, `eau1_anu`, `eau2_anu`, `cine_eau2`, `foret_eau*`, `marais_eau*`, `ecume_anu` | 29 | 120 | 1346 / 595960 | 2.12 % |
  | metal | `pirates_fer01`, `cime_tuy0*`, `machines_*`, `machine_base_tuyo`, `bat_amiral_*`, `petigalion_*`, bars, cages, chains, barrels, the robots' parts | 51 | 1269 | 55 / 82786 | 6.62 % |
  | wet stone | `morbie_pass02`, `eau_sol*`, `eau_frise*`, `eau_mur*`, `eau_bigporte*`, `beach_roche_ss*`, `fond02` | 19 | 427 | 730 / 590300 | 2.91 % |
  | crystal, ice, gold | `cryst21*`; `eau_glace*`; `pirate_tresor*`, `ptiz_cour` | 1 to 3 each | 43 | | 0.02 % |

  What follows from it: metal is worth the most, then wet stone and water. Beams are few but the brightest thing
  where they are (Bast_22, Boat02, Seat_11). One element of lava can be a whole river, so its light has to come from its triangles, not from its middle; and the
  scenery beside lava and acid has their red or green in its stored colours already (Helic_20, Earth_30, Cask_30), so there it is for the actors.
  Lit windows and lamps (`pirates_lampe01`, `amiral_vitro*`, 37 levels) and the shafts of daylight (`cime_lumierety`, 28 levels) are left out: the stored colours have their
  light. Names mislead: `templ_feu_*` is painted stone, `cime_lumierety` no lamp.
- Every pipeline is made while a level loads or at start, none during play.
- Where the device lacks what this needs, Modern is not offered and Original runs.

## Dreamcast render effects

Decided 12.12.2026, not built: the Dreamcast's fog, sprites, volume shadows and bump pass on the OpenGL
driver, started by the script calls the Dreamcast added. Continues after the cleanup.

## Sound

The original's `SND` module with its two drivers linked in: the sample mixer `WAVMWBVR.dll/` in C (the
original's assembler is gone) and the ADPCM decoder `APMmxBVR.dll/` for music and voices, both checked
against the original drivers' output. One output: SDL. The original's timer thread is a thread woken by
the audio device: SDL's callback only wakes it and never mixes itself, because the mixer calls back into
the game's sound module and takes its lock, which must not hold up the audio device's thread. How the
original's drivers work: [history/SOUND.md](history/SOUND.md).

## User folder

`ubi.ini`, options and saves are kept per user: Windows `Documents\UbiSoft\Rayman 2`, Linux the XDG
folders under `UbiSoft/Rayman 2`. A `portable.txt` in the game folder keeps them there;
`RAYMAN2_USER_DIR` names any other folder. On the first start the game folder's files are copied once.

## Startup errors

Every step that can fail at the start shows its reason, writes it to a log in the user folder's `logs`,
and ends with an exit code of its own (`GAM/GAM_errlog.h`). A crash writes its place and call stack to the
log; the next start offers to open a GitHub report.

## Gamepad layout

The standard layout follows the Rayman 3 Xbox version's (README, "Controls"). **Pad customisation:** the
original control page shows and changes the gamepad's buttons while a gamepad is used. Rumble carries the
Dreamcast's script calls over to the PC's matching behaviours.

## Advanced settings and Dreamcast levels

"Port Options" takes the place of the main menu's website entry (`GAM/GAM_advset.c`): the original menu's
own objects, filled with the fork's rows (`gs_a_stSettings`), on the pages Display, Graphics and Modern
graphics. A page holds at most 7 entries. What a build can never do is not on its page; what cannot be used now
is inactive, a page's entry while none of its own can be used.

## Dreamcast loading

Reads the levels of the player's own Dreamcast disc (`DCDATA/`), option `R2_DREAMCAST_LEVELS`: the menu and
the first level load and react; the other levels, their sound and the memory card pages are open. The
data's structures are walked and rebuilt as the PC's (`GAM/Specif/DC*.c`).

## Releases

Version tags `vX.Y.Z`, notes from `CHANGELOG.md`. The packages hold the engine only, never game data.
Windows: a zip per architecture (`tools/win/package.py`). Linux: AppImage, tarball and `.deb` made by
`tools/linux/package.sh` in the workflow, Arch packages from `tools/linux/PKGBUILD`.

## Open decisions

- Big-endian data (Wii U): swap at load time or convert offline.
- Loading without stutter (ROADMAP): which loads happen while the picture runs, and which of them can leave the
  main thread. To measure with slowed file reads before anything is built.
- License: none so far, as the decompilation.
- Physically based lighting's defaults, now that the extras have menu entries.
