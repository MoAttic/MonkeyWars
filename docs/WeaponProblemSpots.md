# Weak spots of the weapons

Where the weapon code can lose a shot, a deployable or its timing. The classes and owners are in
[WeaponTaxonomy.md](WeaponTaxonomy.md). Lines are those of `faff7b5cdd`. Paths are under `code/game/src/`, and `PARTICLE/` is
`ENGINE/PARTICLE/`.

Proof: **test** is shown by a test, **read** follows from the code alone, **data** also depends on an effect record of the ROM
that was not read. Write the failing test first for the last two.

## High

| | Spot | What happens | Proof | Way out |
|---|---|---|---|---|
| P1 | `ENGINE/ANIMPOOL/ANIMPOOL_SPAWNSCENEEFFECT.c:125` | Fixed. All thrown turrets, the bodies of some deaths and the actors of level spawners shared 3 slots of 32. The next turret got nothing and vanished | test | done in commit `0ab54dc3b4`: only spawners are limited, and in a full pool the oldest turret yields |
| P2 | `AI/PLAYERAI/PLAYERAI.c:984`, `:922` | The round is spent before the spawn, and the count that `Particle_SpawnEffectGroup` returns is dropped. Holds for each cartridge weapon with rounds. `EVENTS_SPAWNATTACHEDEFFECT.c:81` drops a failed turret the same way after it landed | read | spend after a spawn that gave an effect, and give the round of a turret back |
| P3 | `PARTICLE/PARTICLE_UPDATESYSTEM.c:169` and `:170`, `PARTICLE/PARTICLE.c:891` and `:906`, `:579` and `:584`, `:596` and `:600`, `PARTICLE/PARTICLE_HASKINDZEROENTRY.c:161` and `:166` | A shot spawns its blast and then frees itself. In a full pool the blast can take the slot of that very shot, if it is the oldest. The free then ends the blast at once | read | take the shot off its list before its events run, as `Particle_ReleaseOwnerEmitters` hides it at `:489` |
| P4 | `PARTICLE/GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c:126` to `:135` | A full pool ends the oldest effect of the lowest list with no blast and no refund. Trails and blood stand in the same pool as an armed mine | data: the list of each effect | keep deployables out of eviction, or give them slots of their own |
| P5 | `PARTICLE/PARTICLE.c:501`, `PARTICLE/PARTICLE_SPAWNINTERPOLATEDTRAIL.c:73` | A trail spawns its full count each tick. At the default 60 Hz that is twice the cartridge, at 240 Hz eight times. It fills the pool of P3 and P4 | read | spawn on a `Game_TimerStep` of a thirtieth of a second, over the way since the last one |
| P6 | `AI/PLAYERAI/PLAYER_DRAWTINTEDPLAYER.c:140` | The burst of the Inflator adds 0.0933 a tick with no step scale. A body swells from 1 to the deadly 4.5 in about 38 ticks: 1.3 s at 30 Hz, 0.6 s at 60 Hz, 0.2 s at 240 Hz | read | multiply by `Game_StepScale(frameStep)` |

## Medium

| | Spot | What happens | Proof |
|---|---|---|---|
| P7 | `PARTICLE/PARTICLE_UPDATESYSTEM.c:484` and `:505` | Both walks keep `next` while the blast of a gel spawns effects. If a full pool reuses `next`, the walk goes on in another list and leaves gel behind. `Particle_RetireOwnedActors` also has P3, as it does not hide the gel | read |
| P8 | `PARTICLE/PARTICLE.c:490` | The events of slot 11 run each tick for each particle. A damage effect there hurts by the tick rate | data |
| P9 | `PARTICLE/PARTICLE_SPAWNCHILDEFFECT.c:40` to `:50`, `AI/WEAPONAI/WEAPONAI_UPDATEHELDFIRE.c:56` to `:79` | A Razor Wind that ends reads and clears `triggered` and `alternate` of the hand. The Scorpion keeps its marker there. A blade that comes back after a switch can give a round or turn the marker over. Nothing writes a refund there | read |
| P10 | `ENGINE/EVENTS/EVENTS_SPAWNATTACHEDEFFECT.c:74` to `:86` | A turret stands at the point of the hit on any plane, walls and ceilings too. Nothing checks for room, another turret or a fighter there | read |
| P11 | `NET/WORLD_SNAPSHOT.c:137` | A snapshot has fighters, particles and platforms. Standing turrets and the shots of packs are missing, so a joined machine shows its own guess | read |
| P12 | `PARTICLE/PARTICLE.c:351`, `PARTICLE/PARTICLE_HASKINDZEROENTRY.c:131` | A mine or an Iron Claw goes off for its owner and for teammates. The Iron Claw starts its damage without `Events_CanDamageActor` | read |
| P13 | `ARMS/ARMS_SHOTS.c:451` | The ring writes over a live pack shot, with no burst, though other slots may be free. A long lived shot is lost after 256 more | read |
| P14 | `AI/PLAYER/PLAYERAI_BUILDFORCEMARKERTRANSFORM.c:125` | A fighter holds 5 timers of damage. A sixth Iron Claw or Inflator hit is dropped, though its round is spent. `test_weapon_fire_damage` pins the drop, so change both | test |

## Low

| | Spot | What happens |
|---|---|---|
| P15 | `PARTICLE/PARTICLE_UPDATESYSTEM.c:163`, `ANIMPOOL_SPAWNSCENEEFFECT.c:112` | A deployable more than 8192 units outside the box around all fighters is freed with no event. The gel is spared |
| P16 | `AI/PLAYERAI/PLAYERAI.c:987` | The blade leaves the hand although its spawn failed. Then nothing gives it back until the weapon changes. The list of the blade makes this rare |
| P17 | `AI/ENEMIES/TURRETAI/TURRET_MOVE.c:69` and `:104` | A turret on a track adds its speed each tick, so it runs faster at a higher rate. A thrown one is safe if its record has no track |
| P18 | `AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c:900` | Close to a marker the pull on a rocket is one unit a tick, not scaled by the step |
| P19 | `AI/WEAPONAI/WEAPONAI_UPDATEHELDFIRE.c:98` | The held fire of the Mag 60 asks for energy, which it does not use. The cartridge does the same |
| P20 | `OVLGAME/PLAYER/PLAYER_RESETPLAYERFORROUND.c:430` | A respawn frees `attachedEffect` with no check of who holds that slot now. It is safe as long as no body is evicted, and the fix of P1 evicts turrets alone |

## Looked at and sound

- A dead turret leaves no state bit for the next one. `placed_actor_number` in `ENGINE/RUMBLE/RUMBLE_SETACTORSTATEBIT.c:27`
  leaves out every actor of the pool.
- A reused particle slot starts clean: `effect_spawn_clear`. Tests `fx_slot_start` and `razor_wind_hits`.
- The sound of a turning turret ends as its state changes, in `Actor_RequestActorState`.
- The shield of the Minigun and the spin of the Razor Wind run on the authored 30 Hz, so they last as long at every tick rate.
- Lifetimes of particles and turrets count game time, not ticks.
- Only the Tek Crossbow and the Plasma Rifle have a sight. It is 3.6 times nearer in every shape of picture and at every field of
  view, moves as fast at every tick rate, slows the mouse and the stick, and comes down with a switch, an empty weapon and a
  death. Test `weapon_zoom`.

## Gaps in the tests

| Class | Covered | Missing |
|---|---|---|
| All | `weapon_fire_matrix`: both modes, costs and refusals of all 22 | it runs with `simFrozen` set, so no shot spawns. No test ties a round to a spawn (P2) |
| Pool | release, reuse and a full pool in `particle_edges` and `test_pools` | a real spawn into a full pool: who is evicted, and a shot that spawns its blast (P3, P4, P7) |
| Trail | a trail of no segment | the count over one second at 30, 60 and 240 Hz (P5) |
| Melee | the blow in `test_fighter_force` | the hit of a swing on a body at each tick rate |
| Returning | `razor_wind_hits` | the return after a weapon switch, with the Scorpion in hand (P9) |
| Deployable | `thrown_turret`, one mine that goes off once | a wall, a ceiling, two on one spot (P10), owner and teammates (P12), four gels |
| Special | the hits in `test_weapon_fire_damage`, the total of a burn at four rates in `test_hazards` | the time to burst at each tick rate (P6) |
| Pack | `pack_arms`, `test_arms_trigger` | more than 256 shots (P13) |
| Network | `world_snapshot` | a turret and a pack shot on a joined machine (P11) |

The `weapon-fire-*` scenarios of [the runner](Runner.md) play both modes of all weapons on a ROM, but count rounds and not what stands.
