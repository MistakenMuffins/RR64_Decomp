# The rubber band

Why can't you shake the others off, and why do you catch them again after a crash? The game ties the riders to you as if with a rubber band: it changes their bikes, and on top of that they wait for you.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## Faster behind, slower ahead

### It's in the bike
The further a rider is behind you, the faster his bike gets. The further he is ahead, the slower. That isn't his riding: the bike itself changes, many times a second. `RR_racerRubberBand`

### By distance
The gap to you makes a bike up to 15% faster or slower. How far away that is reached goes by the level and the rider: the better he is, the shorter his band.

| Full effect at | Best rider of a gang | Weakest |
|---|---|---|
| Level 1 | 40 m | 200 m |
| Level 2 | 70 m | 350 m |
| Level 3 | 80 m | 400 m |
| Level 4 | 110 m | 440 m |
| Level 5 | 170 m | 510 m |

`s_rubber_band_gap`, `g_pace_styles`

### Scooters, Insanity and cops
In these two everybody counts as a best rider: 30 metres on the scooters, 250 on the Insanity level. Cops have the short band of a best rider everywhere. `s_rubber_band_gap`, `g_racer_profiles`

### By place
Places count as well. With 12 racers left it is 0.8% for each place he is away from you, with 8 left it is 1.2%. The fewer are left, the more each place counts. `RR_racerRubberBand`

### The limits
Both together never make more than 25%, up or down. `RR_racerRubberBand`

### Pull and grip change too
A bike that is 15% faster also has about 32% more pull and grip. One that is 15% slower has about 28% less of both. So those behind you also take bends better, and those ahead worse. `RR_racerRubberBand`, `RR_bikeEngineTorque`

### You are the middle of it
In a race alone against the computer, your own bike gets nothing. You aren't helped when you are last, and not held back when you lead. The others are moved around you. `RR_racerRubberBand`

### Unless you leave the course
When the game loses track of where you are on the course, for example more than 100 metres away from it, it measures you against the first rider instead. If he is ahead, your bike gets faster too, until you are back. `RR_racerRubberBand`, `RR_pathCross`

### It was meant to be milder
Riders ahead of you should have been left alone while you ride at a normal speed. A mistake in the test means that [this never happens](bugs.md#riders-ahead-of-you-are-always-slowed). `RR_racerRubberBand`

## They wait for you

The computer riders also hold back on purpose when they are too far ahead. This comes on top of the slower bike.

### Easing off
From a certain lead on, a rider in top gear doesn't open the throttle all the way. The further ahead he gets, the more he eases off. How far down goes by the rider: to between 65 and 90%, and to 50% for cops. `RR_cpuAheadThrottle`

### A speed limit
Further ahead he gets a limit that goes by your own speed. It starts at the speed you ride and sinks to three quarters of it. `RR_cpuAheadSpeed`

### Level by level

| Eases off from | Best rider of a gang | Weakest |
|---|---|---|
| Level 1 | 150 m | 3 m |
| Level 2 | 250 m | 20 m |
| Level 3 | 600 m | 50 m |
| Level 4 | 1200 m | 100 m |
| Level 5 | 11800 m | 1300 m |

| Limit from | Best rider of a gang | Weakest |
|---|---|---|
| Level 1 | 450 m | 100 m |
| Level 2 | 350 m | 150 m |
| Level 3 | 800 m | 250 m |
| Level 4 | 1500 m | 450 m |
| Level 5 | 12000 m | 300 m |

`g_pace_styles`

### Level 5 doesn't wait
There the two best riders of each gang only start to wait at more than 11 kilometres. On the scooters and the Insanity level that goes for everybody except the cops. What is left is the slower bike. `g_pace_styles`

### Standing still doesn't stop them
The limit never goes below 70% of the level's top speed. That is about 89 mph in level 1 and 120 in level 5. If you stop, they still ride away from you. `RR_cpuAheadSpeed`, `g_class_top_speed`

### A crash lets them go
While you are off your bike after a crash, nobody waits. They open the throttle again until you are back on the road. Their bikes stay slower, though. `RR_cpuAheadThrottle`, `RR_cpuAheadSpeed`

## Why there is always a pack

### Places in the pack
All but the best riders have a place in a pack that starts at the first rider and reaches back towards you. A rider who gets ahead of his place may only ride 76% of the top speed until he fits again. The first three computer riders the game picks have no such place and ride freely. `RR_cpuPackSpeed`, `s_pack_places`

### Shorter in level 1, longer in level 5
The pack is at least 40 and at most 90 metres long in level 1, and 10 to 180 metres in level 5. If you are close behind the first rider, or lead yourself, it is switched off. `RR_cpuPackSpeed`, `g_pace_styles`

### Not all of them use full throttle
The weakest riders never open it completely. In level 1 the last of each gang stops at 90%, in level 5 at 97.5%. The best always use all of it. `RR_cpuSetThrottle`, `g_pace_styles`

## Who you ride against

### The Big Game gets harder within a level
Each race you qualify for brings better riders into the next ones, until the level is done. The first two picked are always the best of their gang. `RR_levelRaceEnter`, `RR_cpuPickRiders`

### In Thrash mode you choose
There the setting from "Easiest Opponents" to "Toughest Opponents" does it. It changes who rides and not how strong the rubber band is: better riders have the shorter band and wait later. The first two are the best of their gang here too, even with the easiest setting. `RR_raceSetupRender`, `RR_cpuPickRiders`

## Close together

### The slipstream works the wrong way round
On a real road the one behind gets the slipstream. Here it is the one in front: with a rider within 25 metres behind him he has less air drag, up to 10% when they are very close. It needs at least 34 mph. `RR_racersDraft`

### And it stays (likely)
Nothing takes the bonus back. It fades when the gap opens, but if you are overtaken you keep what you had last, until you get a new one or are put back on the road after a crash. `RR_racersDraft`, `RR_bikeReset`

### A push from the one ahead
Two riders within 50 metres are kept apart: the one further back is pushed away from the other, stronger the closer he is. It is a weak push, but it is there, for you as well as for the others. `RR_racersRepel`

## With several players

### Halfway between you
With several players the band is tied to the place halfway between them, and it works on you too. The player in front gets a slower bike, the one behind a faster one. Your band has the length of a best rider's. `RR_racerRubberBand`

### The speedometer doesn't show it
The number on the screen goes by how fast the wheels turn. The rubber band makes the same turn carry you further, so what you gain or lose doesn't show. `RR_bikeUpdate`

### They wait for the first of you
The computer riders ease off for the player who is furthest ahead, not for the last one. `RR_cpuAheadThrottle`

### Players push each other harder
Between two players the push starts at 75 metres and is two thirds stronger. If you fall more than 500 metres behind, [you are brought forward](bike-health.md#with-several-players). `RR_playersRepel`, `RR_racerCatchUp`

### Deathmatch and Tag
Without a finish there are no places to count. The gap to the leading player counts double instead, so the full effect comes at half the distance. `RR_racerRubberBand`

### Playing the cop
In Cop Mode the band is tied to whoever is in front, not to you. So behind the perps you are the one who gets the faster bike: all 15% at 80 metres, and more for each place. The perps don't wait for you either. `RR_racerRubberBand`, `RR_raceTick`
