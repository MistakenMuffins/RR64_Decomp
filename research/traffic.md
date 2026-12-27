# Traffic

Where do the cars come from, how do they drive, why do some stand still in the middle of an intersection, and where do they go? The other vehicles follow a handful of simple rules, and you are not in any of them.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The counts and distances for the tracks are worked out from the game's own road data. The boxed names under each entry lead to the code itself.

## Where they come from

### 350 metres ahead of you
Vehicles aren't out there waiting. The first one is put on the road once you have ridden 400 to 600 metres, always 350 metres ahead of you. After that the next one comes each time you have covered a certain distance. With several players it goes by the one in front. The computer riders don't count. `RR_trafficSpawn`, `RR_raceStart`

### Stand still and none come
Only the distance you ride brings new vehicles, not the time. If you stop, no more are added.

### How many there are
The race sets a number of vehicles for each kilometre, and they are spread evenly over the way. The Big Game gets much busier from level to level. The totals are about how many get their turn over a whole race:

| | Vehicles per km | Quietest race | Busiest race |
|---|---|---|---|
| Level 1 | 0.2–2 | Milk Run, none | Cakewalk and Bayside, 9 |
| Level 2 | 1–3.5 | Dangerous Detour, 6 | Easy Rider, 18 |
| Level 3 | 1–5 | Twistyland, 9 | Smooth Ride, 47 |
| Level 4 | 2.5–7.5 | The Gauntlet, 37 | Whine Country, 87 |
| Level 5 | 2–15 | Wrecking Machine, 40 | Marathon, 310 |

`g_career_races`, `RR_raceStart`

### An empty first race
Milk Run asks for 0.2 vehicles per kilometre and is about 4.4 kilometres long. That makes less than one vehicle, and the game rounds down. So the first race of the Big Game has no traffic at all, and playing it shows the same. In Marathon, the last one, a new vehicle comes about every 66 metres.

### Thrash mode is different
All of that is for the Big Game. In Thrash mode your own traffic setting decides, whatever the track: 1.5 vehicles per kilometre for light traffic, 5 for normal and 9 for heavy, or 2.5 and 4 for the last two without the Expansion Pak. The setting for cops adds a few more. So the same Milk Run that is empty in the Big Game gets about 7 vehicles with the settings the menu starts with. `RR_raceSetupRender`

### Twelve that never move
Twelve vehicles are part of the scenery. They stand at fixed places in every race and don't count as traffic. Two of them are along Milk Run: a car beside the road after about 1.8 kilometres, and a long truck after about 2.4. `RR_cellSceneryLoad`

### Never more than 20
There can be 20 vehicles at a time, or 8 without the Expansion Pak. When all are in use, the next one is simply left out. The same goes for places in the middle of an intersection and for the last 100 metres before the finish. `RR_trafficSpawn`, `RR_memLayoutInit`

### Which ones
Each vehicle is drawn by lot from 44:

| Kind | Of 44 |
|---|---|
| Cars | 30 |
| Pickups and off-roaders | 8 |
| Long trucks | 3 |
| Ambulances | 2 |
| Police car | 1 |

The police car is in there [by mistake](bugs.md#police-cars-that-do-nothing) and only drives along. The ones that chase you are added separately, in races with cops. `RR_instAddTraffic`

## How they drive

### Half of them come towards you
For each vehicle a coin is tossed: with you or against you. Only police cars always go your way. `RR_trafficPlace`

### 67 mph, all of them
Every vehicle wants to go 30 metres a second, 67 mph, whether it is a car or a long truck and whatever the level. It has that speed from the moment it appears. All brake equally hard, and speed up four times more slowly than they brake. `RR_trafficUpdate`

### One lane
They stay in the lane next to the middle of the road, even where there are more lanes. They never change lanes and never overtake. Only police cars do. `RR_trafficUpdate`

### They only know your road
Vehicles drive along the route of the race and nowhere else. They never turn off, and the side roads are empty. `RR_trafficUpdate`

### They don't see you
A vehicle looks out for other vehicles, and for nothing else. It doesn't brake for you, doesn't swerve and doesn't stop after a crash. If you run into it, it feels nothing and drives on. `RR_trafficUpdate`, `RR_collideBikeTraffic`

### Queues
If another vehicle is in the way within about 30 metres, the one behind brakes to a stop. If two still come within a metre of each other, they share their speeds, so a standing car can get a push from behind. `RR_trafficUpdate`

### Making way for the police
When a chasing police car comes up behind a vehicle, that vehicle moves to the edge of the road and slows to 15 metres a second, 34 mph. Oncoming ones do the same. They stay like that for good: nothing sends them back to their lane. `RR_trafficUpdate`

## Intersections

### They stop, and never go again
There are no traffic lights and no right of way. A vehicle that enters an intersection gets one order: stop. No line of code tells it to go on. So it stands there until it is taken off the road. `RR_trafficUpdate`

### In the middle, not at the line
It only starts to brake once it is in the intersection. From 67 mph it needs about 22 metres, so it comes to rest well inside. Those going your way and those coming towards you both do it, each a little way in from their own side.

### At every one of them
The intersections on the 38 tracks of the Big Game are all long enough for that. Each time, vehicles from both sides come to a stop. Two tracks have no intersection on the way: Bumps N Jumps and Tunnel of Love. Crash and Burn has the most, with seven.

### Then the queue
The next vehicle stops behind the first, and so on. So on a busy track, expect cars standing in and before the intersections, more of them the longer it takes you to get there.

### Police cars roll on
A police car that is chasing somebody doesn't stop at intersections. It only slows down to 67 mph. `RR_trafficUpdate`

### The two ends
Vehicles also stop where the route begins and where it ends. The race's road is all they have. `RR_trafficUpdate`

## Where they go

### Gone with the ground
Nothing counts down and no distance is measured. The world is loaded in squares of 250 metres: the one you are in, one behind you and some ahead. When the square under a vehicle is dropped, the vehicle finds no ground, stops driving and is taken away. `RR_trafficFollowGround`, `RR_worldUpdate`

### About 250 to 500 metres behind you
That is how far back a vehicle lasts while you look ahead. It depends on where in your square you are. With a split screen it stays as long as any player still has that ground loaded.

### They don't come back
A vehicle that is gone is gone. Turn round and the road behind you is empty, apart from those that haven't been dropped yet.

## Small things

### Not every car goes whoosh
Only 3 in 10 vehicles have a passing sound, and each of those only when you come closer than a distance drawn by lot, up to 100 metres. `RR_trafficInit`, `RR_sfxTraffic`

### One ambulance in eight
Every ambulance could be on a call, but only one in eight has its siren on. It drives like all the others all the same, and stops at the next intersection. `RR_sfxTraffic`

### The cars that riders don't see
Each vehicle's number decides which computer rider [doesn't dodge it](driving.md#which-cars-are-his) and hops over it instead.
