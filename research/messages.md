# What the game says

"Glub glub", "Oh $/*+!", "Fruitcake": every message of a race, what sets it off, and the ones you never get to see.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## How the messages work

### Green is you, red is them
The two lines at the left have fixed jobs. The upper one, on green, says what you did to somebody. The lower one, on red, says what happened to you or how you rode. Pedestrians use both. `RR_eventMessageDraw`

### Under three seconds
A message fades over four seconds but disappears once it is down to a third, so you see it for about 2.7. `RR_eventMessageDraw`

### The last one wins
Each line holds one message. A new one replaces the old one at once, even in the same moment. That hides more than you'd think: see [hidden by another message](messages.md#hidden-by-another-message). `RR_eventMessageSet`

### Not with three or four players
With one or two views everybody gets his messages. On a screen split in four there are none, only the warnings in the middle. `RR_raceHudRender`

## What you did

### The upper line

| Message | When |
|---|---|
| Hit Big Jim! | Your blow landed, whatever the weapon |
| K.O.ed Big Jim! | His health is gone, by your blow or because you rammed him |
| Crashed Big Jim! | He crashed within 2 seconds of your hit or bump, or in a chain you started |
| Tag-teamed Big Jim. | You hit him, and within 2 seconds somebody else knocked him out |
| Big Jim says ouch! | You crashed by your own fault, and your bike knocked him out |
| Big Jim went thud! | You hit him last, but somebody else had started the chain |
| Jammed Big Jim! | You put your weapon in his front wheel |
| Splat! | You hit a pedestrian with a blow |
| Bump. | You ran a pedestrian over |

`RR_eventMessageSet`, `RR_racerCrashCount`, `RR_attackHitRacer`, `RR_racerRamRider`

### K.O.ed or crashed
They aren't the same. K.O.ed means the rider ran out of health and fell off. Crashed means the bike went down. The 2 seconds stand still in some cases: [who gets the blame](rap-sheet.md#who-gets-the-blame).

### Cascade!
You make A crash, and A takes B down with him: that is a "Cascade!", on the lower line. It comes again only if a chain gets longer than your longest one in this race. `RR_racerEventRaise`

## What was done to you

### Fourteen words for a beating
The word depends on what he hit you with:

| Weapon | Message |
|---|---|
| Fist or foot | Hit by |
| Spiked club | Nailed by |
| Lead pipe | Bonked by |
| Baseball bat | Beaten by |
| Baton | Clubbed by |
| Hammer | Pounded by |
| Pool cue | Racked by |
| Pipe wrench | Clocked by |
| Banana | Embarrassed by |
| Cattle prod | Prodded by |
| Tazer | Zapped by |
| Mace | Maced by |
| Nunchaku | Whacked by |
| Chain | Cracked by |

`s_weapon_hit_words`

### A hammer that only hits
Tap the button instead of holding it and the rider jabs with his bare hand, whatever he carries except a chain or nunchaku. So a rider with a hammer can give you a plain "Hit by". `RR_riderAttackControls`

### The rest of the lower line

| Message | When |
|---|---|
| Stunned by Big Jim | Cattle prod or tazer |
| Blinded by Big Jim | Mace |
| K.O.ed by Big Jim | Your health is gone |
| Crashed by Big Jim | You crashed, and he is to blame |
| Wrenched by Big Jim! | He jammed your wheel. Any weapon that is swung will do, not just the wrench |
| Stole weapon from Big Jim! | You snatched it out of his hand |
| Weapon swiped by Big Jim! | He snatched yours |
| Busted by Loink | A cop knocked you out |
| Player 1 bit it. | You crashed, and nobody else is to blame. It uses your own name |
| You're roadkill! | A vehicle hit you hard while you were off your bike |

`RR_eventMessageSet`, `RR_collideRiderTraffic`, `RR_riderTakeWeapon`

## Slides and stunts

### Oh $/*+!
Your bike points more than 56 degrees away from where it is going, at 9 mph or more. That can be a slide on the road or a twist in the air. `RR_bikeUpdate`

### Whew.
You swore, a wheel gripped again and you are still on the bike. If you turned far enough on the way, you get a stunt instead. If you crash you get neither. `RR_bikeUpdate`

### 360 endo!
There are three stunts, one for each way a bike can turn:

| Message | The bike turned | From |
|---|---|---|
| 270 rotation! | around like a top | 225 degrees |
| 270 endo! | over its front or back wheel | 225 degrees |
| 180 barrel roll! | over its side | 207 degrees |

The number is rounded to the nearest quarter turn. So a "360 endo!" is anything from 315 to 404 degrees. There is no upper limit, and forwards or backwards makes no difference. `RR_bikeUpdate`

### No 180 endo
A rotation or an endo only counts from 225 degrees, and that is already rounded to 270. Only a barrel roll can say 180, if it is between 207 and 224 degrees. `RR_bikeUpdate`

### One stunt per landing
If you turned in several ways at once, only the first that qualifies is named: rotation, then endo, then barrel roll. And it is only for show. The game counts your stunts but gives you nothing for them. `RR_bikeUpdate`, `RR_combatBonus`

### You have to swear first
The game only looks for a stunt if "Oh $/*+!" came before it. An endo sets it off by itself, because a bike that has gone past vertical counts as pointing backwards. A clean barrel roll doesn't: if the nose stays on course the whole time, you get no message at all. `RR_bikeUpdate`, `RR_axesToEuler`

## In the middle of the screen

### Glub glub
Your bike has stood or lain in water for 0.4 seconds. After 1.9 seconds you are put back on the road. `RR_raceHudRender`, `RR_racerCheckRespawn`

### Catch up!
Only with several players, and not on the circuits: you are more than 400 metres behind the leading player. At 500 the game puts you back 200 metres behind him, which costs your bike as much health as a crash. `RR_raceHudRender`, `RR_racerCatchUp`

### You're it!
In Tag, for whoever has it. `RR_raceHudRender`

### Wrecked
Also only with several players. With one, the race simply ends. `RR_raceHudRender`

### Cheat much?
The three messages for shortcuts are on the [page about the map](map.md#cheat-much).

## After the race

### Wrecked Big Jim
The results give everybody a place and a time, or one of these words before his name:

| Word | Meaning |
|---|---|
| Wrecked | His bike had no health left |
| Busted | A cop knocked him out |
| Cheater | He finished, but saved 5% of the race or more |
| Missing | He was still out there when the race ended |
| Escaped | In Cop Mode: you didn't get him |
| Lame | In the modes with points: a player on the last line of the list |

In Cop Mode a wrecked rider is listed as busted. `RR_raceResultsDraw`, `RR_copResultsDraw`

### The computer riders can be wrecked too
It isn't a joke at their expense. Each fall costs a rider's bike health just like yours, and when it is used up he is out of the race. `RR_racerCheckRespawn`

### The consolation prizes
Finish without prize money in the Big Game and you get one of 21 things, picked by chance: a road map, a pine-scented air freshener, a fruitcake, a refrigerator magnet, a keychain, a souvenir mug, a breath mint, mayonnaise, a paperweight, a gift certificate, a can of soda (warm), a lump of coal, a bar of hotel soap, a travel toothbrush, a chicken pot pie (frozen), a pet rock, a hip flask (empty), a moist towelette, a stick of gum (sugarless), a drink coaster, or an assortment of fine cheeses. They do nothing. `g_consolation_prizes`, `RR_raceEndEnter`

### Too bad you can't pay
The cop says "You're busted!" and the mechanic says "I can fix anything!" If the bill takes you below zero, the cop adds "Too bad you can't pay it!" and the mechanic "Too bad you can't pay!" Then the game is over, and the button to go on is labelled "Bummer". `RR_bustedFineRender`, `RR_repairBillRender`, `RR_gameOverRender`

## The names

### Everybody has two
Each computer rider has a second name for when he is picked twice for the same race. Big Jim, a level 1 Rumbler, is then Diego. `RR_cpuPickRiders`, `src/ai/racer_profiles.c`

### Cops who think
Many cops have a philosopher or a scientist as their second name: Plato and Socrates in level 1, Dennett and Dawkins in level 3, Nietzsche and Kant in level 4, Zeno and Thales in level 5. In level 2 it is Kernighan and Ritchie, who wrote the book on the C language. `src/ai/racer_profiles.c`

### Selfish Gene
A Rumbler of level 5 is named after a book by Richard Dawkins, whom the credits thank. `src/ai/racer_profiles.c`

### You are racing the developers
Most riders of the scooter races have first names from the team's credits: Cory, John, Leif, Dane, Chris, Ben, Brian, Paul, Jenifer. The cops there are Farrell, Ryno, Krager and Rubinelli, all from the publisher's side of the credits. On the Insanity bikes it is the turn of THQ's producers and testers. `src/ai/racer_profiles.c`

### Scan (likely)
One of the Insanity riders is called Scan. The testers in the credits include a Sean, so that is probably a typo. `src/ai/racer_profiles.c`

## What you never see

### Dramatic finish!
Cross the line in the first three while you are crashing, and the game writes "Dramatic finish!" But in the same step it marks you as finished, and the messages are only drawn for those who aren't. So nobody has ever seen it. `RR_raceTick`, `RR_raceHudRender`

### Hidden by another message
Some messages are replaced before the screen is drawn:

- **Zapped, Prodded and Maced:** on your bike you always read "Stunned by" or "Blinded by" instead. The words only show if you are hit while you are already off it.
- **Hit, on a knockout:** the blow that finishes him goes straight to "K.O.ed".
- **K.O.ed by a cop:** becomes "Busted by".
- **Crashed by yourself:** if a crash is your own fault, the game first writes "Crashed by" with your own name, then "bit it."

`RR_attackHitRacer`, `RR_racerCrashCount`

### 3, 2, 1, Go! Oops.
The game has these five words for the countdown, and nothing reads them. What "Oops." was for, the code doesn't say. `s_countdown_words`

### WT_NULL
The list of words for weapons starts with one for no weapon at all. It is only there to fill the place. `s_weapon_hit_words`
