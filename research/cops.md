# Cops

When do the cops show up, whom are they after, and what does it take to get busted? A cop is a computer rider like the others, with a few rules of his own.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The number of cops in each race is worked out from the game's own road data. The boxed names under each entry lead to the code itself.

## When they show up

### Waiting by the road
Cops aren't in the race from the start. The first one is called once you have ridden 333 to 483 metres. He stands 333 metres ahead of you at the right edge of the road, turned a little towards it, with his engine off. As soon as the first rider has passed him, he starts. `RR_copSpawn`, `RR_racerPlaceRoadside`, `RR_racerControlsWaitForLeader`

### Then one call after another
After the first call, the next ones are spread evenly over the race. Only the distance you ride counts, not the time and not what you did. Beating up riders or pedestrians doesn't bring more cops. `RR_raceStart`

### A call can come to nothing
If every cop of the race is already riding, nobody new comes. The same goes if the spot is no good, for example at an intersection. The game doesn't try again until the next call. `RR_copSpawn`

### How a cop comes back
A racer who falls is put back on the road after 5 seconds. A cop isn't. He stays where he is until the next call, and then waits for you 333 metres ahead. So knocking out a cop gets rid of him for a while, and after the last call for good. `RR_racerCheckRespawn`, `RR_copSpawn`

## The Big Game, race by race

"At once" is how many cops can ride at the same time. "Calls" is how many times one is sent out over the whole race, which includes bringing back those who are down.

| Level 1 | At once | Calls |
|---|---|---|
| Bumps N Jumps | 1 | 2 |
| Hard Way | 1 | 2 |
| Cakewalk | 1 | 2 |
| Bayside | 1 | 2 |

| Level 2 | At once | Calls |
|---|---|---|
| Bridge Toll | 1 | 2 |
| Dangerous Detour | 1 | 2 |
| The Scenic Route | 1 | 2 |
| That Dam Race | 1 | 2 |
| Easy Rider | 1 | 3 |
| Swift Impact | 1 | 2 |

| Level 3 | At once | Calls |
|---|---|---|
| Smack and Run | 1 | 2 |
| Wrong Way | 1 | 3 |
| The Edge | 2 | 5 |
| Lethal Ascent | 1 | 2 |
| Whacked Out | 2 | 2 |
| Smooth Ride | 2 | 3 |

| Level 4 | At once | Calls |
|---|---|---|
| Widow Maker | 2 | 3 |
| Beat Down | 6 | 16 |
| Weekend Getaway | 2 | 7 |
| Roadkill | 2 | 3 |
| The Gauntlet | 2 | 3 |
| Whine Country | 2 | 4 |
| Long Walk Home | 3 | 7 |

| Level 5 | At once | Calls |
|---|---|---|
| Wrecking Machine | 3 | 9 |
| Carnage | 1 | 8 |
| Free Fall | 2 | 9 |
| Devious Highway | 2 | 9 |
| Crash and Burn | 5 | 13 |

`g_career_races`, `RR_raceStart`

### Beat Down is the cop race
Six cops against six racers, you included, and a new call about every kilometre. No other race of the Big Game comes close.

### Races without cops
The first race of each level has none: Milk Run, Rush Hour, Twistyland, Ricochet Run and Cliffs of Insanity. `g_career_races`

### Three cops who never come
Merry-Go-Round, Tunnel of Love and Wilderness Retreat each have a cop on their list, and you never meet him. The first two ask for 0 cops per kilometre. Wilderness Retreat asks for 0.1, and at 8.2 kilometres that makes less than one, which the game rounds down to none. `RR_raceStart`

### Two races with only police cars
Bike Mangler and Marathon are the other way round. They ask for cops on the road, but have no cop riders. All that can come is a police car now and then. `g_career_races`

## In Thrash mode

### Your setting decides
Here the menu counts and not the race. The number of calls goes by the length of the track: multiply, round down, and add one. But if it rounds down to 0, nobody comes at all.

| Setting | At once | Calls per km |
|---|---|---|
| No Cops | 0 | none |
| A Few Cops | 1 | 0.2 |
| Some Cops | 2 | 0.25 |
| Too Many Cops | 3 | 1 |

You can't have "Too Many Cops" together with the most opponents: choosing one turns the other down. `RR_raceSetupRender`

### "A Few Cops" can mean none
That is the setting the menu starts with, and it needs a track of at least 5 kilometres. All six tracks of level 1 are shorter, and so is That Dam Race. There you never meet a cop on a bike, only a police car now and then. "Some Cops" is enough to get them. On the scooter tracks even that only works on I Think I Can and Coastal Tour. `RR_raceSetupRender`, `RR_raceStart`

### No cops with several players
Races for several players never have any cops, whatever the track. `RR_multiSetupRender`

### The cheat for mostly cops
It leaves two racers, you and one other. Everybody else becomes a cop, and there is at least one call per kilometre. `RR_raceSetupSingle`

## The chase

### They stay close to you
A cop behind you gets a bike that is up to 15% faster. He gets all of it at 40 metres behind in level 1, and at 170 metres in level 5. Ahead of you it works the other way round and slows him down. The best riders of each gang get the same. `RR_racerRubberBand`

### They don't ride away
This part is only for cops. Once he is 3 metres ahead of you, a cop in top gear eases off the throttle, down to half of it when he is 200 metres ahead. The best rider of a gang only does that from 150 metres on in level 1, and from 1200 in level 4. So a cop keeps falling back to you. `RR_cpuAheadThrottle`, `g_pace_styles`

### It isn't only about you
A cop goes for two riders: the one in front of the race and the one nearest to him. He always wants to hit them, whether it is you or a computer rider. If he can choose between you and another rider close by, he rides up to you. `RR_cpuMainTarget`, `RR_cpuPickOffset`

### Never each other
Cops don't hit other cops. `g_gang_relation`, `g_fight_styles`

### They get quicker, not angrier
They want to hit you in level 1 as much as in level 5. What changes is the pause between two blows: up to 3 seconds in level 1, none at all in level 5. The [Fighting page](fighting.md#how-mean-each-level-is) has all the numbers. `g_fight_styles`

### Shouts and sirens
A cop shouts when he is within 3 metres of the rider nearest to him, but there are at least 20 seconds between two shouts, for all cops together. A hard blow of yours cuts him short. There is also only one siren for all police bikes: you hear the loudest. `RR_sfxCopShout`, `RR_sfxCopShoutStop`, `RR_sfxSiren`

### The silent cops of Insanity
Siren and shouts belong to the police bikes. On the Insanity level the cops ride an Executioner and a Hammerhead, so you hear neither. `RR_sfxSiren`, `RR_sfxCopShout`

## Getting busted

### Only a blow can do it
You are busted when a cop's blow takes the last of your health. It doesn't matter if it is the baton, a fist or a foot. If you crash on your own, or because a cop made you crash with health left, you get back on and ride on. `RR_attackHitRacer`

### A lucky way out
Every blow has two parts: the force of the impact, then the weapon. If the force alone finishes you, the game skips the part that busts you. You are knocked out by a cop and still in the race. More about [the two parts of a blow](rap-sheet.md#the-knockout-that-doesn-t-pay). `RR_racerRamRider`

### Computer riders get busted too
The rule is the same for everybody. A rider busted by a cop is out of the race, so the cops can clear the way for you. `RR_attackHitRacer`

### What it costs
In the Big Game the race is lost and you pay a fine. It goes by the level alone, and it is always cheaper than a wrecked bike:

| | Fine | Wrecked bike |
|---|---|---|
| Level 1 | $150 | $300 |
| Level 2 | $250 | $500 |
| Level 3 | $650 | $1000 |
| Level 4 | $950 | $1500 |
| Level 5 | $1300 | $3000 |

`g_busted_fines`, `g_repair_costs`

### Can't pay? Game over
If you have less money than the fine, the Big Game is over. The cop says "Too bad you can't pay it!" In Thrash mode being busted costs nothing. `RR_bustedFineRender`

### The cop on the screen
There are two pictures, a man and a woman, each with a voice. Which one you see goes by the cop who caught you. `g_cop_picture`, `RR_sfxBusted`

## Police cars

### They can't arrest you
A police car only drives. It can run into you, but only a cop on a bike can bust you. `RR_attackHitRacer`

### They chase whoever is in front
A police car goes for the first rider of the race, not for you in particular. It drives 11 mph faster than he does, but at most 22 mph above the top speed of the level's bikes. Once it is 30 metres ahead of him it goes back to its lane and drives on at normal speed. After 60 seconds of chasing the time is up, and then [something goes wrong](bugs.md#police-cars-that-never-stop-chasing). `RR_trafficUpdate`

### How many there are
Each new vehicle can be a police car, but there are never more than 3 at a time. In Beat Down it is 1 in 11, which makes about five over the whole race. Crash and Burn gets about four, the others about two or fewer. Races with 0 cops per kilometre get none. `RR_trafficSpawn`, `RR_raceStart`

### The harmless ones
A few police cars in ordinary traffic do nothing at all. They are there [by mistake](bugs.md#police-cars-that-do-nothing). Other vehicles [make way](traffic.md#making-way-for-the-police) only for the ones that chase. `RR_instAddTraffic`

## Who they are

### Two for each level
Each level has two cops with their own names:

| | First names | Second names |
|---|---|---|
| Level 1 | Squane, Loink | Plato, Socrates |
| Level 2 | Brady, Marston | Kernighan, Ritchie |
| Level 3 | Furley, Lawson | Dennett, Dawkins |
| Level 4 | Fenton, Donahue | Nietzsche, Kant |
| Level 5 | Stanton, Flanagan | Zeno, Thales |
| Scooters | Farrell, Krager | Ryno, Rubinelli |
| Insanity | Brady, Deth | Brady, Mumber |

`g_racer_profiles`

### Philosophers and programmers
The second names only turn up when a race has three cops or more. Most of them are thinkers. Kernighan and Ritchie wrote the book on C, the language this game is written in. In the Big Game you can only meet Nietzsche, Kant, Zeno and Thales, in Long Walk Home, Beat Down, Wrecking Machine and Crash and Burn. For the others you need "Too Many Cops" in Thrash mode. `RR_cpuPickRiders`

## Playing the cop

### Five tracks, backwards
Cop Mode goes from hard to easy: Wrecking Machine, Widow Maker, Smack and Run, Bridge Toll and Bumps N Jumps. The riders are those of level 5 on all of them. `g_cop_mode_tracks`

### How to bust them
Knock a perp out or make him crash, and he is busted. For you a crash is enough, unlike for the computer's cops. The number at the top is how many perps are left. `RR_scoreKnockout`, `RR_scoreCrash`

### One of them gets away and it's over
The race ends when no perp is left, but also as soon as the first one reaches the finish. It ends too when you fall once, because [your bike has 1 health](bike-health.md#playing-the-cop). `RR_raceIsOver`

### Help from the others
The setting for cops counts here as well. With "Some Cops", two computer cops can join you. What they bust counts as busted, but not as yours. `RR_raceSetupSingle`, `RR_statsCopDraw`

### Shout yourself
The taunt button makes you shout, at most once every 3 seconds, and your siren runs for 5 seconds after it. `RR_sfxPlayerCopShout`, `RR_sfxSiren`
