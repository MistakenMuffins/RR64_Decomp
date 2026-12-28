# The map

Is it one big map or many tracks, how long are the races, what stands along the road, and what happens if you take a shortcut? All races in Road Rash 64 share the same world.

All of this comes from the code and the data of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The lengths and counts are worked out from the game's own road data. The boxed names under each entry lead to the code itself.

## One world

### Every race is on the same map
There are no separate tracks. The game has one network of 128 roads, together about 140 kilometres (87 miles), and a race is just a start, a finish and a list of roads to take. `RR_trackRoadsLoad`, `g_routes`

### 17.5 kilometres across
The world is a square of 70 by 70 tiles, each 250 metres wide. About a third of the tiles are empty. The game loads only the ones around you, 31 at most for each player. `RR_worldInit`, `RR_worldUpdate`

### Even the arenas are out there
Double Eight, Pit of Despair, the Sewers, Figure Eight and the Gravel Pit are places on the same map, out in the south, each with a little road of its own.

### 28 roads without a race
Following all 58 routes from start to finish, 100 of the 128 roads are used. The other 28 belong to no race, about 13 kilometres in all. Most are short links, but one is 3 kilometres long and two others more than 2.

### Leave it and you're put back
If you get off the edge of the world, you are put back on the road at once. `RR_racerCheckRespawn`

## The races

### How long they are
These are the lengths the game shows before the race.

| Level 1 | km | miles |
|---|---|---|
| Milk Run | 4.4 | 2.7 |
| Bumps N Jumps | 5.0 | 3.1 |
| Merry-Go-Round | 4.1 | 2.5 |
| Hard Way | 4.8 | 3.0 |
| Cakewalk | 4.5 | 2.8 |
| Bayside | 4.5 | 2.8 |

| Level 2 | km | miles |
|---|---|---|
| Rush Hour | 5.1 | 3.2 |
| Bridge Toll | 6.0 | 3.7 |
| Dangerous Detour | 5.6 | 3.4 |
| Tunnel of Love | 5.6 | 3.5 |
| The Scenic Route | 5.7 | 3.5 |
| That Dam Race | 4.1 | 2.6 |
| Easy Rider | 5.8 | 3.6 |
| Swift Impact | 5.7 | 3.5 |

| Level 3 | km | miles |
|---|---|---|
| Twistyland | 8.9 | 5.5 |
| Smack and Run | 7.6 | 4.7 |
| Wrong Way | 9.9 | 6.1 |
| The Edge | 8.3 | 5.2 |
| Lethal Ascent | 8.7 | 5.4 |
| Whacked Out | 9.1 | 5.7 |
| Wilderness Retreat | 8.2 | 5.1 |
| Smooth Ride | 9.8 | 6.1 |

| Level 4 | km | miles |
|---|---|---|
| Ricochet Run | 11.4 | 7.1 |
| Widow Maker | 11.9 | 7.4 |
| Beat Down | 15.6 | 9.7 |
| Weekend Getaway | 12.9 | 8.0 |
| Roadkill | 10.5 | 6.5 |
| The Gauntlet | 10.5 | 6.5 |
| Whine Country | 12.0 | 7.5 |
| Long Walk Home | 12.5 | 7.8 |

| Level 5 | km | miles |
|---|---|---|
| Cliffs of Insanity | 16.9 | 10.5 |
| Wrecking Machine | 16.8 | 10.4 |
| Carnage | 15.3 | 9.5 |
| Free Fall | 16.5 | 10.2 |
| Bike Mangler | 16.4 | 10.2 |
| Devious Highway | 17.5 | 10.9 |
| Crash and Burn | 17.3 | 10.8 |
| Marathon | 21.3 | 13.3 |

`g_routes`, `RR_routeLength`

### The ones only Thrash mode has
Scooters have nine short tracks, Insanity eight. Insanity also uses Marathon, and both use The Wall. Cop Mode has [five of the normal ones, backwards](cops.md#five-tracks-backwards).

| Scooters | km | miles |
|---|---|---|
| Rock and Roll | 3.2 | 2.0 |
| Slow and Steady | 2.5 | 1.6 |
| Grocery Run | 2.6 | 1.6 |
| I Think I Can | 5.2 | 3.2 |
| Carnage | 3.0 | 1.9 |
| Country Express | 3.8 | 2.4 |
| Coastal Tour | 4.5 | 2.8 |
| Terminal Ride | 3.7 | 2.3 |
| The Wall | 2.2 | 1.4 |

| Insanity | km | miles |
|---|---|---|
| Pretty Blue | 11.4 | 7.1 |
| Rocket Race | 12.8 | 8.0 |
| Impossible Dream | 25.0 | 15.6 |
| Crashmaster 3000 | 18.6 | 11.6 |
| Low Earth Orbit | 13.8 | 8.6 |
| Downtown | 13.0 | 8.1 |

`g_scooter_tracks`, `g_insanity_tracks`, `g_cop_mode_tracks`

### The longest of all
Impossible Dream, 25 kilometres. Not even Marathon comes close.

### Two called Carnage
One is a level 5 race of 15.3 kilometres, the other a scooter race of 3.0. They have nothing in common but the name.

## Shortcuts

### Cheat much?
You may leave the road, and the game keeps count of the distance you save. It has something to say when you have saved this much of the race:

| Saved | Message |
|---|---|
| 1% | "Cheat much?" |
| 2.5% | "Cheating is frowned upon." |
| 5% | "Cheaters never prosper." |

`RR_racerTrackUpdate`

### In the Big Game 5% ends the race
At the third message your bike stops obeying and rolls out, and six seconds later the race is over for you. In Thrash mode you may go on, but the results list you as "Cheater". `RR_racerTrackUpdate`, `RR_raceResultsDraw`

### It all adds up
It isn't about one big shortcut. Every bit you save during the race goes on the same account. On Milk Run 5% is about 220 metres, on Marathon more than a kilometre. `RR_racerTrackUpdate`

## The ground

### What slows you down
Every bit of ground is one of a dozen kinds, each with its own grip and speed.

| Ground | Grip | Speed lost |
|---|---|---|
| Road | full | none |
| Soft shoulder | 98% | 4% |
| Rock shoulder | full | 4% |
| Dirt road | 82% | 4% |
| Dirt or grass | 67% | 15% |
| Rock | 98% | 15% |
| Water | 125% | 30% |

`g_surface_props`

### Glub glub
You can ride through water for almost two seconds. After that you are put back on the road, with "Glub glub" on the screen. `RR_racerCheckRespawn`

## Along the road

### 2,716 things
That is how many objects stand by the roads, of 176 kinds. The most common one is the phone pole, 152 of them, followed by pine trees. All of them stand at fixed places in every race.

### Where to see what
All of these stand within 150 metres of the road:

- **Most of the 55 wind turbines:** The Scenic Route, Twistyland, Weekend Getaway, Marathon, Pretty Blue, Impossible Dream
- **Radio telescopes:** The Edge, Beat Down, Cliffs of Insanity, Bike Mangler, Downtown
- **13 sheep, one dog:** Bumps N Jumps, Easy Rider, Smooth Ride, Whine Country, Free Fall, Marathon, Crashmaster 3000, Country Express
- **11 greenhouses:** Whine Country, I Think I Can
- **Chinatown's street lamps:** Hard Way, Widow Maker, Crash and Burn, Downtown
- **The only elk:** Tunnel of Love, Smooth Ride, Roadkill, Marathon
- **Lifeguard towers:** Beat Down, Cliffs of Insanity, Coastal Tour, Wrong Way

### Thrash Ridge Vistas
There is one sign with that name on the whole map. You pass it on Long Walk Home and on Devious Highway.

### No jumping
Five signs forbid it. They stand along the same roads as the radio telescopes.

### Hit a cow
There are 18 brown cows by the road, and the game has a sound for hitting one hard. It has another for horses. `RR_sfxCowHit`, `RR_sfxHorseHit`

### Never put up
The cartridge holds many things that are never placed by the road: hot-air balloons, a blimp, a sailing ship, sailboats, a windsurfer, gravestones, cactuses, a caribou, a whole train, and signs for Oaktown, the airport and "Patrolled by aircraft".
