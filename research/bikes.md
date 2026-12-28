# The bikes

How fast is each bike really, what do the bars in the shop mean, and is a dearer one of the same level any better? The game has 20 bikes to buy, three special ones, and a few that were never sold.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The top speeds are worked out from the engine, the gears and the air drag in it. The boxed names under each entry lead to the code itself.

## All of them

### Sport bikes
The DuMotos and Firecrackers are light and short. The Thrashers ride them. In each level the cheaper one weighs 175 kilos and the dearer one 186. The three numbers are the shop's bars for acceleration, handling and durability, in percent.

| Bike | Lv | Price | Bars |
|---|---|---|---|
| DuMoto 500 | 1 | $1,550 | 3/20/40 |
| Firecracker 400 | 1 | $1,700 | 3/15/50 |
| Firecracker 650 | 2 | $3,100 | 25/40/50 |
| DuMoto 600 | 2 | $3,600 | 25/35/60 |
| Firecracker 700 | 3 | $6,250 | 45/60/60 |
| DuMoto 750 | 3 | $7,350 | 45/55/70 |
| Firecracker 900 | 4 | $12,700 | 65/80/70 |
| DuMoto 959 | 4 | $13,700 | 65/75/80 |
| Firecracker 1300 | 5 | $23,000 | 85/100/80 |
| DuMoto 1100 | 5 | $25,000 | 85/95/90 |

`g_shop_bikes`, `s_bike_stats`, `s_body_param_table`

### Cruisers
The Rattlers and Razorbacks are longer and heavier, with bigger engines. The Rumblers ride them. In each level the cheaper one weighs 227 kilos and the dearer one 237.

| Bike | Lv | Price | Bars |
|---|---|---|---|
| Rattler 600 | 1 | $1,500 | 15/8/40 |
| Razorback 650 | 1 | $1,600 | 20/3/50 |
| Rattler 800 | 2 | $3,000 | 35/25/50 |
| Razorback 750 | 2 | $3,500 | 40/20/60 |
| Rattler 950 | 3 | $6,150 | 55/45/60 |
| Razorback 900 | 3 | $7,250 | 60/40/70 |
| Rattler 1100 | 4 | $12,200 | 75/65/70 |
| Razorback 1200 | 4 | $13,700 | 80/60/80 |
| Rattler 1500 | 5 | $22,000 | 95/85/80 |
| Razorback 1600 | 5 | $24,000 | 100/80/90 |

`g_shop_bikes`, `s_bike_stats`, `s_body_param_table`

## How fast they are

### Same level, same top speed
All four bikes of a level reach exactly the same speed on a flat road. They have the same gears, and the engine simply can't turn any faster.

| Bikes | Top speed |
|---|---|
| Level 1 | 127 mph |
| Level 2 | 138 mph |
| Level 3 | 149 mph |
| Level 4 | 161 mph |
| Level 5 | 176 mph |
| Scootster 125 | 68 mph |
| Executioner, Hammerhead | 316 mph |

The [rubber band](rubber-band.md) can add or take away up to a quarter, and the speedometer doesn't show that. `g_bike_param_table`, `RR_bikeEngineTorque`, `RR_racerRubberBand`

### What a cruiser gives you
It pulls harder. A cruiser's engine is about a third stronger than a sport bike's of the same level, and that is more than its extra weight costs. So it gets to the same top speed sooner. `g_bike_param_table`

### What the dearer one gives you
In each level, both kinds come in a cheaper and a dearer version. The dearer one has slightly more pull, weighs about 10 kilos more, and its bike takes [one more crash](bike-health.md#the-dearer-bike-takes-one-more-crash). It isn't any faster.

### All of them brake alike
The brakes are the same on nearly every bike in the shop. Only the Rattler 950 and the Razorback 900 have ones that are 3% stronger. The Scootster's are about half as strong, those of the two Insanity bikes 70% stronger. `g_bike_param_table`

### Some float, some drop
In a jump, gravity isn't the same for all bikes. It is 10% weaker for the DuMoto 500, Firecracker 700 and 1300, and Rattler 600, 950 and 1500. It is 10% stronger for the DuMoto 600 and 959, Razorback 750 and 1200, and the Scootster. This follows nothing but the bike's number in the list. `RR_bikeInit`

### Five gears, or six
Level 5 bikes and the two Insanity bikes have six gears, the Scootster has three, all others five. The game always shifts for you. `RR_bikeAutoShift`

## The shop

### The bars are only a picture
Nothing in the race reads the three bars. They are numbers somebody typed in for the shop. They do give a fair idea, though: the acceleration bars rank the bikes in the right order, and 10% of durability inside a level stands for the one extra crash. `s_bike_stats`

### Buying is how you move up
In the Big Game the shop sells the bikes of the next level. Qualifying in every race of your level isn't enough: you only move up once you ride one of those. The new level then gives you one weapon with it. `RR_bikeShopRender`, `RR_qualifiedRender`

### $60,000 that nobody pays
The Executioner and the Hammerhead have a price in the list, $60,000 each. You never pay it, because they can only be picked in Thrash mode, where bikes cost nothing. `g_shop_bikes`

## The special ones

### The Scootster 125
It weighs 100 kilos, has three gears, and its wheels are closer together than on any bike in the shop. It is free, and it only comes in the scooter races.

### The Executioner and the Hammerhead
They are twins: 306 kilos, the longest bikes in the game, all three bars at 100%, and an engine that turns up to 16,000 times a minute. The air also slows them only a fifth as much as any other bike. That makes 316 mph possible, if you find a road that is straight for long enough. `g_bike_param_table`, `s_body_param_table`

### Police bikes
There are five, one for each level, with the same top speeds as the bikes you can buy. You get to ride one in Cop Mode.

## Never sold

### The DMG 750
The game's list has a bike called DMG 750, with its bars filled in at 30 / 33 / 35 and a model of its own. It would be about as fast as the level 3 bikes. No shop has it. `s_bike_names`, `s_bike_stats`

### Three without a name
Three more places in the list are called "Unused". They have engines and weights, but no bike to go with them. `s_bike_names`

### What the developers called them
The picture files on the cartridge still have the names from development. The DuMoto 500 was raceshark, the Firecracker 400 racesquid, the Razorback 1200 hogdaddy, the Rattler 1100 hogchoppa and the Scootster simply vespa. The Executioner and the Hammerhead were specialC and specialD, and the DMG 750 was the fighterguppy.
