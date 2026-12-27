# Bike health and pickups

Why does a bike last for five crashes in one race and look finished after three in another? Every fall costs the same. What changes is how much health the bike starts with, and the game never gives you the number.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## How much a bike can take

### Every fall costs 19
Whenever you come off the bike, it loses 19 health. It makes no difference how: a car, a wall, a knockout or a weapon in the wheel, at any speed. Bumps and blows that leave you in the saddle cost the bike nothing. `RR_bikeRiderGetOff`

### The dearer bike takes one more crash
The shop sells two bikes for each gang in every level, and one of the two always has 20 health more. It is the dearer one: Firecracker 400, then the DuMotos from the 600 up, and every Razorback. The code does it by the bike's number: odd numbers get the extra 20. That is worth one more crash. `RR_bikeInit`

### Which crash wrecks you
This is for one player, starting with a full bar and taking no repairs.

| Level of the race | Cheaper bike | Dearer bike |
|---|---|---|
| 1 and 2 | 4th crash (60 health) | 5th crash (80 health) |
| 3 | 5th crash (80) | 6th crash (100) |
| 4 | 6th crash (100) | 7th crash (120) |
| 5 | 7th crash (120) | 8th crash (140) |

`s_bike_max_health`

### Three crashes and the bar looks empty
With a cheaper bike in level 1 or 2, three crashes leave 3 health out of 60. That is a twentieth of the bar, so it looks as if the bike is finished, and the next crash does wreck it. With the dearer bike, 23 out of 80 are still left at that point. `RR_raceHudRender`

### The bar doesn't tell you
The lower of the two bars is the bike, the upper one is you. Both show only how full they are. A full bar looks the same with 60 health as with 140, so one crash takes away almost a third of it on one bike and a seventh on another. `RR_raceHudRender`

### The level counts, not the bike
The health goes by the level of the race, and of the bike only the extra 20 counts. A level 2 bike in a level 2 race is no tougher than a level 1 bike in level 1, although the shop shows a longer durability bar for it. `RR_bikeInit`, `s_bike_stats`

### The special bikes
The Scootster in a scooter race is wrecked on the 6th crash. In an insanity race it is the 8th on a Hammerhead and the 9th on an Executioner. `s_bike_max_health`

## The others

### Computer riders get half as much again
Their bikes have one and a half times the health that yours would have. In levels 1 and 2 the riders on the cheaper bikes are wrecked on the 5th crash. Those on the dearer ones take 7, and in later levels everybody lasts longer.

| Level of the race | Cheaper bike | Dearer bike |
|---|---|---|
| 1 and 2 | 5th crash | 7th crash |
| 3 | 7th crash | 8th crash |
| 4 | 8th crash | 10th crash |
| 5 | 10th crash | 12th crash |

`RR_raceGridSetup`, `g_racer_profiles`

### Cops can't be wrecked
A cop's bike loses health like any other, but only racers can be wrecked, and a cop doesn't count as one. A cop who is down is brought back later, further along the road. `RR_racerCheckRespawn`, `RR_copSpawn`

### With several players
Every player's bike has twice the health. In levels 1 and 2 that means the 7th crash instead of the 4th, or the 9th instead of the 5th. But if you fall more than 500 metres behind the leader you are brought forward, unless it is a circuit, and that costs 19 too. It never wrecks you: at least 1 health is left. `RR_raceGridSetup`, `RR_racerCatchUp`

### Ped Hunt, Deathmatch and Tag
Here the bike is as good as new every time you are put back on the road, so it can't be wrecked. `RR_bikeReset`

### Playing the cop
Your bike has 1 health. One fall and the race is over. `RR_bikeInit`, `RR_raceIsOver`

## Repairs

### Two crashes back
A repair gives the bike 38 health, exactly two crashes, but never more than it started with. Take one after your first crash and half of it is wasted. With a full bar it does nothing, and it is gone all the same. `RR_riderTakePickup`

### Nothing else mends it
You heal while you ride, but the bike doesn't. Between crashes its health stays where it is until you find a repair. Every race starts with a full bar. `RR_riderUpdate`, `RR_bikeInit`

### Saved while lying down
The game only looks whether the bike is wrecked when you are due back on the road, about five seconds after the crash. A rider who slides or tumbles into a repair in that time still picks it up. That can save a bike that was already done for. `RR_racerCheckRespawn`, `RR_riderTouchPickup`

### The bill
Wreck the bike in the Big Game and you pay $300 in level 1, then $500, $1000, $1500 and $3000. `g_repair_costs`

## Pickups

### What lies on the map
There are 114 fixed places on the whole map, and what lies at each never changes. A race puts out those within 400 metres of its course.

| Pickup | Places | What it does |
|---|---|---|
| Repair | 19 | 38 health for the bike |
| Quad damage | 16 | Blows do 4 times the damage for 25 seconds |
| Double damage | 13 | Blows do twice the damage for 25 seconds |
| Hammer, pool cue, nunchaku | 9 each | Weapon |
| Lead pipe | 7 | Weapon |
| Spiked club, chain, cattle prod | 5 each | Weapon |
| Baseball bat, pipe wrench, tazer | 4 each | Weapon |
| Baton | 3 | Weapon |
| Mace | 2 | Weapon |

`g_spawn_points`, `RR_pickupsPlace`

### Taken is taken
In the Big Game, and in any other race for one player except as the cop, nothing new appears. What somebody picks up is gone until the next race. Computer riders pick things up too, just by riding into them. `RR_raceSetupSingle`, `RR_collidePlacedRun`

### New ones with several players
With several players, or when you play the cop, something new can appear every 1000 metres, 350 metres ahead of the leader. There are never more than 3 above the number at the start. What it is goes by chance, all 16 kinds alike, so a repair is 1 in 16. In Ped Hunt, Deathmatch and as the cop, quad damage comes instead of a repair. In Tag everybody has quad damage already, so neither damage pickup appears. `RR_pickupSpawn`

### Damage doesn't add up
Only the last damage pickup counts. Take double while you still have quad, and you are down to double. The 25 seconds start again each time. The blows also push harder, 3 times for double and 6 times for quad. `RR_riderTakePickup`, `RR_attackPushBody`

### Four of each weapon
You can carry four of each kind. A fifth stays on the road. In the Big Game you keep what you picked up for the next race. `RR_riderAddWeapon`, `RR_raceKeepWeapons`

### The banana that isn't there
The code keeps bananas out of the Big Game before level 5. But none of the 114 places has a banana, so there is nothing to keep out. The only ones on the road are those that appear by chance with several players or as the cop. `RR_pickupsPlace`
