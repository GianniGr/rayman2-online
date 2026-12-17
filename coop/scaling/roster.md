# Enemy health scaling evidence

These are candidates for the scaling policy. The tables separate initial actor data from live HP. A positive maximum alone cannot identify a damageable enemy. Scripted controllers and cinematic actors can also have HP.

## Ordinary encounters

The retained map-entry traces from `qa/coverage.py` contain current and maximum HP. The static triple comes from the matching GOG level snapshot and includes the third ceiling byte. IDs here are zero-based personal IDs. The network sends ID plus one.

| Map and personal ID | Family and full model | Initial HP / max / ceiling | Observed HP / max |
| --- | --- | --- | --- |
| Water_10 85, 88 | crab / MIC_Krab | 3 / 3 / 3 | 3 / 3 |
| Water_10 23 | pirate_sbire / FRH_sbire_gnak | 0 / 0 / 0 | 6 / 6 |
| Morb_00 43 | piranha / MIC_PiranhaSauteurVisible | 5 / 5 / 5 | 5 / 5 |
| Astro_00 21 | pirate_sbire / MIC_SbireNinja | 3 / 3 / 3 | 3 / 3 |
| Bast_10 18 and Earth_10 71 | pirate_sbire / OLD_SBIRE_alarme | 15 / 0 / 0 | 6 / 6 |
| GLob_10 30 | pirate_sbire / ARG_SimpleSbire | 3 / 3 / 3 | 3 / 3 then 6 / 6 |
| GLob_30 15 | araignee / ARG_Araignee | 5 / 0 / 0 | 5 / 0 then 6 / 6 |

Use live initialized values. Skip zero maximum and dead actors. Recheck script-driven replacements without multiplying an already scaled value. The piranha model also appears with zero HP on other instances. Wire names stop at 15 characters, so verify full names before expanding the roster.

## Scripted encounter candidates

The following level-specific actors are distinct from nearby cameras and effect objects. Their HP data comes from disk. A scripted victory condition may ignore the standard health fields entirely.

| Map and personal ID | Family / model | Initial HP / max / ceiling | Custom bits |
| --- | --- | --- | --- |
| Water_20 22 | garde_tfeu / STN_ouodeugwod | 3 / 3 / 3 | 0x0 |
| Helic_30 13 | garde_tfeu / STN_fayagwod | 0 / 0 / 0 | 0x210100 |
| Plum_20 72 | araignee / ARG_Araignee | 0 / 0 / 0 | 0x4000 |
| Vulca_20 40 | jano / OLD_jano_boss | 0 / 0 / 0 | 0x204022 |
| Morb_20 15 | Clark / SUN_Clarky | 0 / 0 / 0 | 0x4132 |
| Rhop_10 19 | Rhop / SUN_Rhop_MK1 | 10 / 0 / 0 | 0x4102 |

A later native survey on Rhop_10 recorded actor 20 at 10/0 through WORLD tick 5071. Its script then initialized 24/24 at tick 5072 and maintained it across 6,989 samples. This establishes the initialized pool for the exact shell actor. The host checks the actual native pool on each step. No frame threshold or inferred phase change controls gameplay. The two-, three- and four-player tiers are 36, 48 and 60.

The named Plum_20 boss shares its model with ordinary spiders 29, 42 and 49. Exclude Jano's mouth, Clark's laser controller, the two Rhop_Cine actors, Mapmonde display models and cinematic variants. Verify actual hit processing, phase thresholds and one defeat event before enabling each boss. No boss fight was played through for this review.

## Reproduction

Read local map SNA blocks using the retail layout in `Rayman2.exe/src/GAM/Specif/WideStdG.c`. Match the family, model and personal type lists and verify the referenced superobject has actor type 2. Compare offsets 0x21–0x23 for HP and 0x24 for custom bits. None of the listed bosses has the projectile, collectable or Rayman bit. Exclude recycled Always actors (miscellaneous flag 0x10), deactivated objects and inactive actors. Compare matching WORLD records against `qa/coverage.json` for the map and build. The summary stores family and model names only. Entry samples do not establish later combat behavior.
