# The weapons

What does each weapon do, how do you steal one, which one do you start with, and who has the wheel jam? There are thirteen weapons, and most of them are the same weapon with a different number.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. How much damage a blow does is on the [fighting page](fighting.md#what-a-blow-does). The boxed names under each entry lead to the code itself.

## All of them

### Thirteen weapons
Push is how hard a hit shoves the other bike to the side. A held punch has 490.

| Weapon | What it does | Push |
|---|---|---|
| Pool cue | 313 damage | 560 |
| Spiked club | 336 damage | 580 |
| Lead pipe | 360 damage | 600 |
| Baseball bat | 384 damage | 620 |
| Baton | 436 damage | 660 |
| Pipe wrench | 490 damage | 700 |
| Banana | 490 damage | 700 |
| Hammer | 548 damage | 740 |
| Nunchaku | 700 damage | 1000 |
| Chain | 700 damage | 1000 |
| Cattle prod | stuns for 1.5 s | 100 |
| Tazer | stuns for 3 s | none |
| Mace | blinds for 3 s | none |

`s_weapon_damage`, `s_weapon_push`

### Eight weapons, one swing
The club, pipe, bat, baton, hammer, cue, wrench and banana are all swung with the very same move. A long pool cue reaches no further than a hammer, and none of them is quicker. Only the damage and the push differ, so among these the hammer is simply the best. `g_attack_moves`

### Chain and nunchaku are slower but wider
They take longer to wind up, and they hit in a circle half as big again. There is no quick jab with them either: they are always swung. `g_attack_moves`

### The banana is a wrench
It does the same damage and gives the same push as the pipe wrench. You will hardly ever see one, because [none of the places on the map has it](bike-health.md#the-banana-that-isn-t-there). `s_weapon_damage`

### The hardest shove is a kick
A quick tap on the kick button does no damage at all, but it pushes the other bike with 2000, twice as hard as a chain. `g_attack_moves`

## The wheel jam

### C-Down and C-Right together
This puts your weapon into the other one's front wheel. The wheel stops dead and the bike goes over it. The faster he is, the harder he flies. `RR_racerJamWheel`

### Only with the eight you swing
The jam needs a club, pipe, bat, baton, hammer, cue, wrench or banana. With your fists or any other weapon the same buttons give a kick. `RR_riderAttackControls`

### It costs the weapon
You lose the weapon, but only if it goes into the wheel. If you miss, you keep it. `RR_collideBikeRider`

## Stealing

### Punch into his swing
You need your fists selected, not just a tap with a weapon in hand. Then punch with C-Right while the other one's weapon is coming at you. If your fist meets the weapon, it is yours, and his blow does nothing. The game's control page only says "Steal Weapon (Tap while fist selected)". A held punch works as well. A backhand or a kick doesn't. `RR_collideRiderRider`

### Everybody can do it
The rule is the same for all riders, so they can take yours the same way. He who loses his last one of a kind goes on with the next weapon he has, or with his fists. `RR_riderTakeWeapon`

### A fifth one is lost
If you already have four of that kind you get nothing, but he still loses his. `RR_riderTakeWeapon`, `RR_riderAddWeapon`

## Which ones you get

### One with each level
In the Big Game you get a weapon when you enter a level. In Thrash mode it is the one you start with.

| Level | Sport bike | Cruiser |
|---|---|---|
| 1 | Lead pipe | Spiked club |
| 2 | Baton | Baseball bat |
| 3 | Cattle prod | Pool cue |
| 4 | Mace | Tazer |
| 5 | Pipe wrench | Hammer |
| Scooters | Mace | Cattle prod |
| Insanity | Hammer | Hammer |
| Cop Mode | Baton | Baton |

`g_level_weapon`

### Deathmatch and Tag
In a Deathmatch the players start with a pipe wrench, in Tag with a hammer. `RR_raceGridSetup`

### Computer riders carry one
Each of them has a weapon of his own that he brings to every race, whatever the mode. Anything more he has to pick up or steal. `g_racer_profiles`, `RR_raceGridSetup`

### You keep them in the Big Game
Whatever you have at the end of a race you have at the start of the next, up to four of each kind. The rest lies on [114 fixed places](bike-health.md#what-lies-on-the-map) along the roads. `RR_raceKeepWeapons`

## Small things

### New weapon, new choice
Whatever you pick up or steal goes straight into your hand, even if it is worse than what you had. `RR_riderAddWeapon`

### Which side you hit
The nearest rider decides whether you swing left or right. With nobody close by, it is the side you steer to. `RR_riderAttackControls`

### It works on more than riders
A blow can also hit a vehicle, which is what the [Cage rattler](rap-sheet.md#cage-rattler-is-for-hitting-not-crashing) award is about, and any weapon that does damage knocks a pedestrian down.

### Nothing to wave
You taunt by waving a weapon. That needs one of the eight you swing. With the prod, tazer, mace, chain or nunchaku in hand, L does nothing. `RR_riderAttackControls`
