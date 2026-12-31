# Weapons by class

Which code owns each weapon, by how the weapon behaves. The known weak spots, P1 to P20, are in
[WeaponProblemSpots.md](WeaponProblemSpots.md). Pack weapons are described in [ModPackWeapons.md](ModPackWeapons.md).

Baseline: `faff7b5cdd`. Paths are under `code/game/src/` and `PARTICLE/` is `ENGINE/PARTICLE/`. The effect records (lifetime,
contact radius, list, what a hit spawns) are data of the ROM and not in this repository.

## Weapons of the cartridge

The records are `ammo[]` and `weapons[]` in `DATA/NATIVE/dispatch.c:566` and `:716`. A bot, and a view in low detail, fires the
effect numbers from 1200 up. No gun of the cartridge hits at once: each bullet is a particle that flies.

| Id | Weapon | Class | First mode: effect, cost | Second mode | Step of the raised weapon |
|---|---|---|---|---|---|
| 0 | Warhammer | melee | swing | charged swing | `Weaponai_TryEnterAlternateAmmoMode` |
| 1 | Razor Wind | returning | 1044, 10 energy | 1069, 20 | `Weaponai_UpdateAnimatedFiringMode` |
| 2 | Tek Crossbow | projectile | 1000, 10 energy | 1003 explodes, 25 | `Weaponai_UpdateAlternateFire` |
| 3 | Mag 60 | bullet | 1009, 1 bullet | 1073 burst, 25 | `Weaponai_TryEnterAmmoCostState` |
| 4 | Shotgun | bullet | 7, 1 bullet | 1081, 12 | `Weaponai_TryEnterAlternateAmmoMode` |
| 5 | Assault Rifle | bullet | 1075, 1 bullet | 1079 aimed, 1 | `Weaponai_UpdateAlternateFire` |
| 6 | Minigun | bullet | 1017, 2 bullets | shield, energy | `Weapon_UpdateNormalFireAction` |
| 7 | Plasma Rifle | projectile | 1013, 10 energy | 1046, 5 | `Weaponai_UpdateAlternateFire` |
| 8 | Freeze Gun | projectile | 1029, 3 energy | 1051 burst, 50 | `Weaponai_UpdateAlternateFire` |
| 9 | Flare Gun | projectile, sticks | 1025, 10 energy | 1027, 50 | `Weaponai_UpdateAlternateFire` |
| 10 | Grenade Launcher | grenade | 1015, 1 explosive | 1061 gas, 1 | `Weaponai_TryEnterAlternateStateEight` |
| 11 | Scorpion | projectile | 1004, 1 explosive | force marker, free | `Weaponai_UpdateForceMarkerTrigger` |
| 12 | Napalm Gel | deployable | 1007 to 1054, 1 explosive | sets off all gel | `Weapon_UpdateSpecialFireAndAmmo` |
| 13 | Emaciator | beam | 1019, 10 energy | 1022 surge, 100 | `Weaponai_ToggleFiringModeWithAmmoCheck` |
| 14 | Inflator | special | 1032, 10 energy | 1074 burst, 50 | `Weaponai_UpdateSpinAndAlternateFire` |
| 15 | Chest Burster | special | 1023, 5 energy | 1049, 50 | `Weaponai_TryEnterChargedAlternateMode` |
| 16 | Raptor Claw | melee | swing | second swing | `Weaponai_UpdateAlternateFire` |
| 17 | Mite Bite | melee | bite | second bite | `Weaponai_UpdateAlternateFire` |
| 18 | Cerebral Bore | homing | 297, 1 of slot 3 | none | `Weaponai_UpdateAlternateFire` |
| 19 | PFM Mine | deployable | 1034, 1 of slot 4 | none | `Weaponai_UpdateAlternateFire` |
| 20 | Iron Claw | deployable | 1038, 1 of slot 6 | none | `Weaponai_UpdateAlternateFire` |
| 21 | Sentry Turret | deployable | 1036, 1 of slot 5 | none | `Weaponai_UpdateAlternateFire` |

The Freeze Gun and the Chest Burster leave nothing in the world, so they are no deployables.

## What the weapons of the cartridge share

| Step | Owner |
|---|---|
| Trigger | the step above, then `Weaponai_TryRequestFiringState` in `AI/WEAPONAI/WEAPON_UPDATEALTERNATEFIRE.c:53` |
| May it fire | `Weaponai_CanStartFiring` in `AI/WEAPONAI/WEAPONAI_INITIALIZESWITCHANDREQUESTIDLE.c:69`, `Player_HasAmmoForMode` in `AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.c:1820` |
| Shot | an animation event, then `Playerai_DispatchWeaponFireEffect` in `AI/PLAYERAI/PLAYERAI.c:959` |
| Rounds | `Playerai_SpendRounds` in the same file, **before** the spawn (P2) |
| Spawn | `Particle_SpawnEffectGroup` in `PARTICLE/GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c:735` |
| Move and hit | `Particle_Update` and `Particle_HitTarget` in `PARTICLE/PARTICLE.c`, `Particle_UpdateTypedMotion`, `Unicol_MoveActorWithCollision` |
| Damage | `Events_DeliverContactEffect`, `Events_ApplyDamageEvent`, `Playerai_ApplyDamagePacket` |
| End | `step_particle` in `PARTICLE/PARTICLE_UPDATESYSTEM.c:161`, `Particle_Release`, `Particle_FinishActorEffects` |
| View model | `Weapon_DrawWeaponLookupModel` in `AI/WEAPON/WEAPON.c:226` |
| World model | `Particle_DrawRenderListPass` for a shot, with its light in `code/renderer/r_shots.c` |
| Sound | `Playerai_StartPrimaryAttachedSound` and its `Secondary` twin for the hands, `Particle_PlaySpawnSound` for a shot |

## Pools

| Pool | Slots | When full |
|---|---|---|
| Particles, `g_world.batchSlotPool` | 128, for all but the standing turret | `effect_spawn_allocate` ends the oldest effect of the lowest list, up to the list of the new one. Else it gives nothing |
| Scene actors, `g_world.effectPool` | 32, of which level spawners fill 3 on a match level | `Animpool_AcquireSceneEffect` gives nothing. A thrown turret first ends the oldest one |
| Pack shots, effects, lines in `ARMS/ARMS_SHOTS.c` | 256, 256, 128 | a ring: the next slot is written over (P13) |

## Classes

**Melee: 0, 16, 17.** An event of the swing spawns a short particle. It costs no round. `pull_weapon_hit` in
`ENGINE/EVENTS/EVENTS_APPLYDAMAGEEVENT.c:350` moves a hit on the held weapon to the body.

**Bullet: 3 to 6.** Straight particles. `Weaponai_DecaySpinAndActivateEffect` raises the shield of the Minigun and
`run_fuelled_effect` in `PLAYER_UPDATEPLAYERCAMERA.c:1555` drains it.

**Projectile: 2, 7, 8, 9, 11.** A bolt or a flare sticks by `attachParticle` and `stop_at_impact` in `PARTICLE/PARTICLE.c`.
The marker of the Scorpion, `Playerai_ToggleForceMarker`, bends rockets in `Playerai_ApplyPlayerForces`.

**Homing and returning: 1, 18.** `Particle_SteerSoundTrackingParticle` steers the Bore to the lock of
`Playerai_UpdateAimAndLockMarker`. `Particle_SteerHoming` flies the Razor Wind back, and `Particle_FinishActorEffects` sets
`fireEnabled`, which puts it in the hand again.

**Grenade: 10.** Gravity and bounce come from the effect record, read in `spawn_set_physics`.

**Deployable: 12, 19, 20, 21.**

| | Placed by | Works in | Limit | Ends by |
|---|---|---|---|---|
| Napalm Gel | hit of 1007, `hang_flare` on a body | list 1 of the pool | 3 a fighter, `Weaponai_WeaponBlocked` | `Particle_ReleaseOwnerEmitters`, or the death of its owner |
| PFM Mine | 1034 arms as 1078, then 1035 | `touch_players` in `PARTICLE.c:344` | none | first fighter in reach, or its lifetime |
| Iron Claw | 1038 opens as 1039 | `touch_players`, `Particle_HandlePlayerContact` | none | as the mine |
| Sentry Turret | `Events_SpawnAttachedEffect` in `ENGINE/EVENTS/EVENTS_SPAWNATTACHEDEFFECT.c:44` | `AI/ENEMIES/TURRETAI/`, shots 1063 by `Barrel_SpawnActorEffect` | the 32 slots of the pool, then the oldest one ends | 200 shots, 45 seconds or its health |

**Beam and special: 13, 14, 15.** `Weaponai_UpdateSpinAndRepeatCue` fires the Emaciator each time `cueTimer` runs out.
`AI/PLAYER/PLAYER_DEATH.c:570` to `:595` shrinks, swells or bursts a body.

## Pack weapons

`WeaponOperations` in `code/game/include/WEAPONS/WEAPON_RACK.H` is the contract. `make_record` in `ARMS/ARMS_LOAD.c:265` fills it.

| Step | Owner |
|---|---|
| Trigger | `PackArms_Tick` in `ARMS/ARMS_HANDS.c:267`, `Arms_Step` in `code/fighter/arms_trigger.c` |
| Rounds | `spend`, then `discharge`. A shot always finds a slot |
| No projectile model | `ray` in `ARMS/ARMS_SHOTS.c:416`: one sweep, for `hitscan`, `beam` and `melee` |
| Projectile model | `throw_shot`, `step_shot`, `turn_back` for a boomerang |
| Damage | `strike` for a hit, `burst` for a splash |
| Models | `Arms_DrawView`, `Arms_DrawHeld`, `PackArms_DrawWorld` |
| Sound | `Arms_HandCue`, `Arms_ShotCue`, `Arms_Cue` |

No pack weapon stays in the world as a mine or a turret does.
