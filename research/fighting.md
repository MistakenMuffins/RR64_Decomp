# Fighting

When do the other riders decide to hit you, and why does it get so much worse from level to level? The code has clear answers. Nobody attacks out of the blue: each rider rolls the dice about you every few seconds, and the level decides how the dice are loaded.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## Who gets picked

### Two targets
Each rider watches two others: whoever leads the race, and whoever is nearest. So if you lead, everybody has an eye on you. Further back, only those who have you next to them think about you. `RR_cpuMainTarget`, `RR_racerNearest`

### A roll of the dice
For each of the two, a rider asks: do I want to hit this one? A random number gives a yes or a no, and the answer holds for 10 to 15 seconds. Then the dice roll again. That is why somebody can suddenly turn on you, or suddenly lose interest. `RR_cpuAttack`

### What counts and what doesn't
The chance goes by your gangs, by whether you are a player or a computer rider, and by what you did before. Your health, your weapon and how long the race still lasts play no part.

## How mean each level is

This is the chance that an ordinary rider wants to hit you in the Big Game, before you have done anything, and the pause between two attacks. The best riders of each gang differ a little.

| | Level 1 | Level 2 | Level 3 | Level 4 | Level 5 |
|---|---|---|---|---|---|
| Rival gang | 21–28% | 56% | 80% | 90% | 100% |
| Your own gang | 6–8% | 12% | 10% | 9% | 8% |
| Cops | 100% | 100% | 100% | 100% | 100% |
| Pause, riders | 2–3 s | 0.8–1.5 s | 0.3–0.5 s | 0.1–0.3 s | none |
| Pause, cops | 1.5–3 s | 0.75–1.25 s | 0.2–0.4 s | 0–0.2 s | none |

With no pause at all, only the length of the swing itself holds them back. `src/ai/fight_styles.c`

### It becomes personal
In level 1 the riders would rather hit each other: the chance for a computer rider of a rival gang is 70%, or 35% for those who ride behind you, against 21 to 28% for you. By level 5 it is the other way round. For you it is 100%, for each other 50%, or 25% behind you.

### In Thrash your bike picks your enemies
Outside the Big Game you belong to no gang, so the game goes by your bike. On a sport bike the cruiser riders are out to get you, and on a cruiser the sport riders. On a special bike it is everybody. Those on your own kind of bike are calmer, but not as calm as a gang of your own would be. `src/race/race_setup.c`

## Grudges

### They remember
Riders keep a list of who swung at them, who hit them and who knocked them out. Each entry raises the chance at the next roll. This is what one blow that lands does to an ordinary rider's chance:

| | Level 1 | Level 2 | Level 3 | Level 4 | Level 5 |
|---|---|---|---|---|---|
| Rival, before | 28% | 56% | 80% | 90% | 100% |
| Rival, after | 67% | 100% | 100% | 100% | 100% |
| Own gang, before | 8% | 12% | 10% | 9% | 8% |
| Own gang, after | 19% | 24% | 17% | 17% | 18% |

`RR_grudgeAttack`, `RR_grudgeHit`, `RR_grudgeKnockout`

### Some of it is forgotten
When you crash and are put back on the road, part of the list is wiped. From level 4 on, every knockout counts for the whole race.

### Revenge comes late
A rider who is hit should think again at once. Because of [a bug](bugs.md#they-forget-to-hit-back) that doesn't happen, and it can take 15 seconds until the next roll. Only a knockout works as meant: the two riders nearest to you think again within 2 seconds.

### Cops hold no grudges
They don't need any. Their chance is 100% from the start.

## The attack

### Coming closer
A rider who wants to hit you moves over to a place beside you, on the inside of the next bend. In level 3 an ordinary rider starts at 20 metres from the leader, and the best ones at 40. They don't speed up or brake for it. `RR_cpuPickOffset`

### Ramming
In levels 4 and 5 the place they steer for jumps to your other side once they are next to you. You are in between, so they ride right into you. `RR_cpuMainTargetOffset`

### Choosing the blow
Punch, backhand or kick, each as a quick tap or a held swing: six moves, all equally likely. They hit with the weapon they hold, and never change it. `g_cpu_attacks`

### Hitting the wrong one
A blow goes at the nearest rider, and that isn't always the one it was meant for. There is one exception: if the nearest is of the same gang and somebody else within 3 metres isn't, that one gets it. `RR_attackSide`

### The wheel jam comes late
A weapon in your front wheel throws you over the handlebars. Computer riders only try it near the end, after 85 or 90% of the race, and rarely: 5 to 10% of their moves. Except in level 4, where ordinary riders plan it for 70% of them. That number stands out so much that it may be a typing mistake for 7%, but the code can't prove it. Level 1 riders and cops never try. `RR_racerJamWheel`

## What a blow does

Every rider has 1100 health and gets 25 back each second on the bike. The last column is worked out from the damage alone. A real fight also has health coming back, and the force of the blow.

| Blow | Damage | Blows to knock you off |
|---|---|---|
| Punch, tap or held | 160 / 240 | 7 / 5 |
| Backhand, tap or held | 180 / 260 | 7 / 5 |
| Kick, held | 250 | 5 |
| Pool cue | 313 | 4 |
| Spiked club | 336 | 4 |
| Lead pipe | 360 | 4 |
| Baseball bat | 384 | 3 |
| Baton | 436 | 3 |
| Pipe wrench, banana | 490 | 3 |
| Hammer | 548 | 3, sometimes 2 |
| Nunchaku, chain | 700 | 2 |
| Cattle prod | stuns for 1.5 s | – |
| Tazer | stuns for 3 s | – |
| Mace | blinds for 3 s | – |

A tapped kick does no damage to the rider. It only shoves the bike. `s_weapon_damage`, `g_attack_moves`

### Why two hammer hits can be enough
Everybody says the hammer takes three hits, but in play two are sometimes enough. The code shows why. Two hits with the hammer do 1096 damage, 4 short of a knockout. But each blow also takes a little extra health for the force of the impact, and that can close the gap. The rider heals in the meantime, so the second hit has to come quickly: half a second after the first, both together need about 17 extra damage, after one second 29, after two seconds 54. `RR_racerRamRider`

### Where the force comes from
Every blow moves at the same speed, 30 metres a second on top of your own. What changes is how squarely it lands: a blow straight into the rider counts in full, a glancing one hardly at all. Moving towards each other as it lands adds a little. Twice the force does four times the extra damage. `RR_bodyPairImpulse`, `RR_weaponBodyUpdate`

### Holding the button doesn't hit harder
With clubs, bats, hammers and the like, letting go within 0.2 seconds gives a quick jab with your fist. Hold the button longer and the weapon comes out. The chain and the nunchaku are always swung. From then on it makes no difference how long you hold it: the damage and the speed stay the same. Holding only lets you choose the moment. `RR_riderAttackControls`
