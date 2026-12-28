# The cars

Which cars drive around in Road Rash 64, how big are they, and which can you hop over? The names below aren't shown anywhere in the game. They come from the picture files on the cartridge.

All of this comes from the code and the data of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. How the cars drive, and why they stop at intersections, is on the [traffic page](traffic.md). The boxed names under each entry lead to the code itself.

## All of them

### Real cars
The developers named the files after real cars. Each new vehicle is drawn from 44, all equally likely, and most models are in there more than once, in several colours. The sizes are what the game uses when you hit them.

| Vehicle | Of 44 | Long | Tall |
|---|---|---|---|
| Station wagon | 4 | 5.5 m | 1.7 m |
| VW Golf | 4 | 4.1 m | 1.5 m |
| Accent | 4 | 4.6 m | 1.4 m |
| Ford Mustang | 3 | 5.3 m | 1.4 m |
| Eclipse | 3 | 4.9 m | 1.6 m |
| Honda CRX | 3 | 4.6 m | 1.4 m |
| BMW | 3 | 5.3 m | 1.1 m |
| Ford Ranger | 3 | 6.4 m | 1.6 m |
| Dodge Ram | 3 | 6.6 m | 2.0 m |
| Chevy Blazer | 3 | 5.7 m | 1.8 m |
| Ford Aerostar | 1 | 5.0 m | 1.7 m |
| Aerostar again | 1 | 5.3 m | 1.1 m |
| Corvette | 1 | 5.7 m | 1.2 m |
| Eagle | 1 | 4.6 m | 1.3 m |
| Taxi | 1 | 5.9 m | 1.5 m |
| Police car | 1 | 6.2 m | 1.7 m |
| Ambulance | 2 | 6.9 m | 2.8 m |
| Container truck | 2 | 15.7 m | 4.7 m |
| Log truck | 1 | 15.7 m | 3.5 m |

`RR_instAddTraffic`, `g_road_object_defs`

## Hopping over them

### Everything but ambulances and trucks
A vehicle under 2.05 metres [can be hopped over](driving.md#you-can-do-it-too). The Dodge Ram just fits, with 3 centimetres to spare. Only the ambulance and the three long trucks are too tall from a flat road. `RR_bikeHitVehicle`

### A van as low as a sports car (likely)
The Aerostar is in there twice. One of the two has the size of the BMW, down to the centimetre, so it is only 1.13 metres tall when you hit it, however tall it looks. Most likely the numbers were copied and never changed. `g_road_object_defs`

## Never on the road

### The hot dog truck
There is a hot dog truck in the list, and its number does get drawn. But the game turns it into an ambulance each time, which is why ambulances are twice as common as they should be. One hot dog truck does exist: it stands by the beach, along Wrong Way, Beat Down, Cliffs of Insanity and Coastal Tour. `RR_instAddTraffic`

### The Beetle
The cartridge holds a complete VW Beetle that nothing in the game uses. A dark blue BMW, a second dump truck and a hay wagon share its fate.

### A whole train
An engine, a boxcar, a tanker, a flatbed and a caboose are on the cartridge too, and the game knows how big they are. None of them is ever placed along a road.

## Parked for good

### Twelve that belong to the scenery
They [never move](traffic.md#twelve-that-never-move): three Dodge Rams, three Rangers, two Blazers, a station wagon, an Aerostar, a log truck and the hot dog truck. The car and the long truck beside Milk Run are a Dodge Ram and the log truck.

### And some for work
Three bulldozers, three excavators, two dump trucks and a tractor stand around as well. They count as things by the road, not as vehicles.

## Small things

### Some names don't fit
A few pictures don't show the colour in their name. bmw_yellow is dark blue, CRX_pink is green, and fordmustang_gold is purple.

### They have no health
You can hit a car as often as you like and with anything you like. Nothing on it breaks, and it [doesn't even slow down](physics.md#cars-feel-nothing).
