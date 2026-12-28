# Pedestrians

Who are the people on the road, why do they walk up and down, and why does nobody jump out of the way? They are the simplest beings in the game: they know how to walk, how to stand and how to fall over.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The counts for the tracks are worked out from the game's own road data. The boxed names under each entry lead to the code itself.

## Where they come from

### 350 metres ahead of you
Like the cars, they appear while you ride. The first one comes once you have covered 350 to 500 metres, and always 350 metres ahead of you. The next ones follow each time you have ridden a certain distance. If you stand still, nobody new comes. `RR_propSpawn`, `RR_raceStart`

### Riders far ahead never meet them
Only your distance counts, not that of the computer riders. A rider who is more than 350 metres ahead of you has passed the spot before anybody stands there. `RR_raceTick`

### One in five stands in the middle
40 in 100 are put at the right edge of the road, 40 at the left, and 20 right in the middle of it. `RR_propPlace`

### How many there are
The Big Game sets a number for each kilometre, race by race. This is about how many you meet on the whole way:

| | Per km | Fewest | Most |
|---|---|---|---|
| Level 1 | 0.2–1 | 0 | 5 |
| Level 2 | 0.5–3 | 3 | 15 |
| Level 3 | 0.5–3 | 5 | 21 |
| Level 4 | 0.1–1.5 | 2 | 19 |
| Level 5 | 0.1–3 | 2 | 49 |

`g_career_races`, `RR_raceStart`

### The races with the most
Hard Way and Bayside in level 1, Dangerous Detour in level 2, Smack and Run in level 3, Weekend Getaway in level 4, and Wrecking Machine in level 5. In that last one somebody new comes about every 330 metres. `g_career_races`

### Nobody on Milk Run
It asks for 0.2 per kilometre and is about 4.4 kilometres long. That is less than one person, and the game rounds down. In the Big Game the first race has no pedestrians, just as it has [no traffic](traffic.md#an-empty-first-race). `RR_raceStart`

### In Thrash mode you choose
There your setting counts, whatever the track. The menu starts with "A Few Pedestrians", so even Milk Run gets about four. The last column is without the Expansion Pak.

| Pedestrians | Per km | Without Pak |
|---|---|---|
| No | 0 | 0 |
| A Few | 1 | 1 |
| Some | 2.5 | 1.5 |
| Lots of | 3 | 2.25 |

You can't have "Lots of Pedestrians" together with "Heavy Traffic": choosing one turns the other down. `RR_raceSetupRender`

### Never more than 20
There can be 20 at a time, or 8 without the Expansion Pak. Those lying on the road count too. `RR_propAlloc`, `RR_memLayoutInit`

### 21 looks, one body
Each one gets one of 21 outfits by chance. The body under it is the same for all: 1.8 metres tall and 50 kilos. `RR_instAddProp`, `RR_propInit`

## What they do

### Walk, stand, turn round
They walk for 2 to 3 seconds, stand for 2 to 4, turn round and walk back. That is all they ever do. It takes them 5 to 7 metres along the road, and then the same way back. `RR_propUpdate`

### Now and then one runs
Each time somebody sets off again, there is a chance of 3 in 50 that he runs instead: 11 mph instead of 6. It looks as if he runs from you, but it is only the dice. `RR_propUpdate`

### They don't see you
They look at nothing at all, not at bikes, not at cars and not at each other. Nobody jumps aside, and nobody steps in your way on purpose. `RR_propUpdate`

### They walk through walls
As long as somebody is on his feet, the game doesn't test him against walls, posts and other fixed things. Only once he is knocked over do they stop him. `RR_collideStaticAll`

### A step down is enough
If the ground suddenly drops by more than 30 centimetres under him, he falls and doesn't get up. Nobody has to touch him for that. `RR_propKeepOnGround`

### Nobody looks out for them
The computer riders [don't dodge them](driving.md#they-don-t-dodge-people), and they don't aim at them either. The cars [don't brake](traffic.md#they-don-t-see-you). If one gets run over, it's by accident. `RR_cpuAvoidTraffic`, `RR_trafficUpdate`

## Hitting them

### Any touch is enough
Somebody who stands or walks goes down as soon as your bike touches him, however slow you are. It even counts if you stand still and he walks into you. `RR_collideBikeProp`, `RR_bodyPairImpulse`

### One hit and it's over
They have 100 health like you, but it plays no part: any blow with a bit of damage takes all of it. Whoever is down stays down, and hitting him again counts for nothing. `RR_attackHitProp`, `RR_racerRunOverProp`

### Splat or Bump
"Splat!" means you hit him with a weapon, a fist or a foot. "Bump." means you ran him over. The total below it counts both. `RR_attackHitProp`, `RR_racerRunOverProp`

### What it brings
In the Big Game each one is worth [$1 times the level](rap-sheet.md#the-combat-bonus) at the end of the race and goes on your rap sheet. It doesn't bring any [more cops](cops.md#then-one-call-after-another). In Thrash mode it only counts for the statistics. `RR_scorePedHit`

### Run over by a car
A moving car knocks them down as well. Nobody gets the point then, and there is nothing left for you to score. `RR_collidePropTraffic`

### A wheelie doesn't save him
If you hit somebody in a wheelie, the bike hops over him as it does over a car. He goes down all the same. `RR_bikeHitProp`

### The hop is too weak (likely)
Over a person the bike jumps much less than over anything else. A number that should give it a good push is added at the wrong place in the sum. `RR_bikeHitProp`

### They all have the same voice
Whoever you hit, the cry is always one of a male rider's light cries. `RR_sfxPropStruck`, `RR_sfxBikeHitProp`

## Where they go

### Gone with the ground
They don't get up and nobody comes for them. They are taken away when the piece of the world under them is dropped, [250 to 500 metres behind you](traffic.md#about-250-to-500-metres-behind-you), just like the cars. `RR_propUpdate`, `RR_worldUpdate`

## Ped Hunt

### Only here with several players
In the menu for several players all other games have no pedestrians, and you can't change that. Ped Hunt has 6 per kilometre, twice as many as "Lots of Pedestrians". It is for one or two players. `RR_multiSetupRender`

### Four at the start, four at the finish
On top of that, four people stand close together just after the start. Four more appear on the finish line when the first rider is 400 metres away from it. `RR_raceSetupMulti`, `RR_raceStart`

### One point each
It doesn't matter if you hit them or run them over. The computer riders get points too, but they don't go after anybody. `RR_scorePedHit`

### The first one home ends it
The race is over as soon as anybody finishes, computer riders included. Then the most points win, not the first place. So being first is only good if you are also ahead on points. `RR_raceIsOver`

## Left in the game

### Wandering about
There is code for people who start out standing and then walk off in any direction. It never runs, because everybody is set to walk up and down. `RR_propPlace`, `RR_propUpdate`

### Two slower walks
Next to running and walking there are two slower speeds, 2 mph and 1 mph. Nobody uses them. `s_walk_speeds`
