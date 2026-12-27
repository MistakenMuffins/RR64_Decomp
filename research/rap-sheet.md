# The rap sheet

After a race the game reads you your crimes: batteries, accidents caused, hit and runs. What exactly counts, who gets the blame for a crash, and when do you get an award like "Punching bag"?

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## The crimes

### Five lines
These are the crimes on the sheet. One you didn't commit is left out.

| Line | What counts |
|---|---|
| Batteries | Every blow of yours that lands on a rider or a cop |
| Accidents caused | Riders and cops you knocked out or made crash |
| Hit and runs | Pedestrians you hit or ran over |
| Resisted arrest | Blows you took from cops |
| Assaulted officer | Blows you landed on cops |

`RR_statsSoloDraw`

### Any blow is a battery
Jab or hammer, it counts as one. So does a blow that only stuns or blinds, and even one on a rider who already lies on the road. A short kick against somebody's bike doesn't count. `RR_attackHitRacer`, `RR_collideBikeRider`

### A blow on a cop counts twice
It is a battery and an assault on an officer. If it brings him down it is an accident caused as well.

### Resisting arrest is getting hit
You don't have to do anything for this one. The line counts how often the cops hit you, not how often you got away. `RR_attackHitRacer`

### Hit and run without a bike
A pedestrian counts whether you hit him with a weapon, run him over, or land on him after flying off your bike. If you made somebody crash and his loose bike runs a pedestrian down, that one is yours too. Each pedestrian counts once. `RR_collideRiderProp`, `RR_collideBikeProp`, `RR_racerRunOverProp`

## Who gets the blame

### Two seconds
If you hit or bump somebody and he crashes within 2 seconds, the accident is yours. After that it is his own fault. The clock stands still while he is in the air, sliding, stunned or blinded, so it can take longer. `RR_racerNoteBump`, `RR_hitInfoTick`, `RR_racerCrashCount`

### Chains
If the rider you brought down takes others with him, their crashes are yours as well. The game follows the chain back to the one who started it. `RR_racerCrashCount`

### A jammed wheel gets no credit (likely)
Put a weapon in somebody's front wheel and he goes over the handlebars, but the accident isn't put on your sheet. That is probably a mistake. The game starts the 2 seconds and forgets to note who did it. If somebody had hit him just before, the accident goes to that one. `RR_racerJamWheel`

## The awards

### You have to be the worst
After the crimes come the awards. You only get one if nobody in the race did it more often, and the computer riders and cops count too. In a tie the award is yours.

| Award | At least | What for |
|---|---|---|
| Most wanted | 1 | Cops knocked out or made to crash |
| Punching bag | 2 | Blows taken |
| Master thief | 1 | Weapons snatched |
| Cage rattler | 2 | Blows on vehicles |
| Butterfingers | 1 | Weapons snatched from you |
| Lightning rod | 2 | Times stunned |

`RR_statsAwardsDraw`, `RR_statTop`

### Cage rattler is for hitting, not crashing
Riding into a car doesn't count. You have to hit it with your fist, foot or weapon. The sheet says "Damaged 3 cars!", but it counts blows, so three on the same car will do. The car itself [feels nothing](traffic.md#they-don-t-see-you). `RR_collideRiderTraffic`

### Butterfingers is only about theft
A weapon you put in somebody's wheel is gone too, but it doesn't count as lost. Only one that is snatched out of your hand does. `RR_riderTakeWeapon`

### In the Big Game there is room for seven lines
Five crimes and six awards make eleven lines, but in the Big Game an award is left out once the page is full, after seven lines. If you did all five crimes, only two awards can follow, and the last ones on the list have the worst chances. In the other modes the text shrinks until there is room again. `RR_levelStatsPost`, `RR_statsPost`

## What it is worth

### The combat bonus
The sheet itself pays nothing, but some of the same deeds pay the combat bonus of the Big Game. The sum is multiplied by the level you are on:

| Pays | Deed |
|---|---|
| $10 | Rider of another gang, knocked out or made to crash |
| $20 | Cop, knocked out |
| $1 | Pedestrian |
| Nothing | Rider of your own gang |
| Nothing | Cop, made to crash |

`RR_combatBonus`

### The knockout that doesn't pay
A blow does its damage in two steps: first the force of the impact, then the weapon. If the force alone takes the last bit of health, the knockout goes on the sheet as an accident, but the game skips the part that notes the gang or the cop. So there is no bonus for it, and a cop knocked out like that doesn't count for "Most wanted". It works the other way round too: if a cop's blow finishes you like that, you go down, but you aren't busted. See also [why two hammer hits can be enough](fighting.md#why-two-hammer-hits-can-be-enough). `RR_racerRamRider`, `RR_attackHitRacer`

## The screen

### One line every second and a half
The lines come one by one, each with its own sound: a smack and a cry for batteries, a shouting cop for resisted arrest, an electric shock for the lightning rod. In the Big Game you can press on at any time. Lines that haven't appeared yet are lost. `RR_statLineHidden`, `RR_levelStatsPost`

### Not if you're busted or wrecked
Riding alone, you only see the sheet if you finish. Get busted or wreck your bike, and the game goes straight to the bad news: in the Big Game that is the fine or the repair bill. `RR_racerCheckRespawn`

### With several players
Each crime names only the player who did it most, and is left out if a computer rider did it more often. If nothing is left the sheet says "Nothing of interest". Riding alone you get an empty page instead. `RR_statsMultiDraw`

### As a cop
When you play as a cop there are other lines: how many perps were busted, how many of them by you, and how many are still at large. Get them all and it says "You have laid down the law!" `RR_statsCopDraw`

### Forgotten at once
The counts start from zero in each race. The save file has room for a total of all of them, but it is never filled. [Other statistics](bugs.md#statistics-nobody-sees) are saved and never shown. `RR_racerEventsClear`

### Counted, but not on the sheet
The game also counts your wheelies, the vehicles you hopped over and the riders of your own gang you brought down. Nothing ever reads those counts. `RR_racerEventAdd`

### A heading nobody sees
The cartridge has two pictures for the heading "Rap sheet". The second one lies among the pictures of the Big Game, but the Big Game uses the same one as Thrash mode. `RR_statsBackdropDraw`
