# Wacky physics

Why do bikes fly like that, why does a small bump sometimes sling somebody into the sky, and why does one crash take half the field with it? Some players call this the most chaotic race on the N64. Part of it is on purpose, and part of it is sums that go wrong.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. For the big launches we also ran 3,480 short test races, 90 seconds each with 14 riders, through a copy of the physics that is checked against the original's. The boxed names under each entry lead to the code itself.

## Slung into the sky

### Tap something small, fly for miles (likely)
You ride along, clip something small, and the bike shoots up out of sight. Players have filmed it, and it is real. When the bike tips forward and only its front wheel is on the ground, the game works out how hard the ground has to push that wheel. At some angles this sum goes wild and asks for a push of many tonnes. For normal riding there is a limit that throws such a result away. For the front wheel alone there is none, most likely because it was forgotten. `RR_bikeForcesStoppie`, `RR_bikeForcesRiding`

### Why the small thing matters
The thing you hit doesn't throw you. It only tips the bike forward or puts it at a strange angle, and the ground does the rest. In our tests a front wheel threw a ridden bike more than 20 metres up 12 times, and 10 of those came right after it had touched something. That leaves out the Sewers, where the steep walls are enough to do it. One bike had just hopped over a pedestrian: the ground pushed with about 65 tonnes, and it went 192 metres up.

### Almost a mile
The highest bike with somebody on it was thrown 1,555 metres up, just short of a mile. In launches that hard the rider mostly comes off at once and the bike goes up without him. Those who stayed on got up to 131 metres, and one who was thrown off flew 662.

### How rare it is
Launches of more than 100 metres came 11 times in all those races. For a single rider that is about once in 110 hours, but with 14 of them on the road, somebody goes up about once in 8 hours. Those were computer riders, who keep to the road. If you ride wilder than they do, you may see it more often.

### A pull becomes a push (likely)
Loose bikes have a launch of their own. While both wheels slide, the sum can ask the ground to pull the bike down very hard. The game does have a limit here, but it loses the minus sign, so the strongest pull turns into the strongest push. A bike without its rider then shoots up at about 150 mph and gets more than 100 metres high. `RR_bikeForcesSliding`

### Wheelies can do it too
The sum for a bike on its rear wheel has no limit either. It goes wrong less badly, but a few of the launches over 100 metres began in a wheelie. `RR_bikeForcesWheelie`

### The end of the flight
After 10 seconds in the air you are put back on the road, and 5 seconds after a crash. So nobody sees the end of a really big one. `RR_racerCheckRespawn`

### Faster than sound
No bike and no rider can go faster than 350 metres a second, which is 783 mph and a bit more than the speed of sound. Reaching that limit counts as a crash. `RR_bodyIntegrateLinear`, `RR_bikeUpdate`

## Flying on purpose

### Weaker gravity in the air
On the ground gravity is 20, twice as strong as the real 9.8, which keeps the bikes stuck to the road. In the air it fades to 14 within a second, so jumps last longer than they should. Some bikes fall 10% slower than that and some 10% faster. `g_physics`, `RR_bikeForces`

### No wind up there
Air resistance only counts while the bike touches the ground. In a jump nothing slows it down. `RR_bikeForces`

### Up and over
A bike in a wheelie or in the air that runs into something is thrown almost straight up, once, instead of stopping. The push is 2 metres a second plus an eighth of the speed at which it hits. That makes between 2 and 3 metres of height at 134 mph, enough for a [car](driving.md#you-can-do-it-too) but nowhere near a big launch. `RR_bikeCanHopOver`, `RR_bikeHitVehicle`, `RR_bikeHitWall`, `RR_bikeHitPost`

### Spins, flips and rolls
If the bike goes sideways and you still land it on its wheels, the game looks at how far it turned. More than 225 degrees round or head over heels counts as a stunt, and so do 207 degrees of a barrel roll. `RR_bikeUpdate`

## Crashes that get out of hand

### Cars feel nothing
A bike weighs 175 to 237 kilos in this game and a rider 40. When they run into a moving vehicle, only they are pushed. The vehicle drives on as if nothing had happened. `RR_bikeHitVehicle`, `RR_bodyHitVehicle`

### Tyres that suddenly bite (likely)
A sliding tyre can catch the ground by chance, with up to ten times its grip, and flip the bike over. That is meant for the edge of the road, where the ground changes. When only one wheel slides, the game forgets to check that, so it can happen in the middle of smooth asphalt. The more sideways you go, the likelier it gets. `RR_bikeForcesRearSlide`, `RR_bikeForcesFrontSlide`

### Hitting the ground hardly slows you (likely)
When a bike slams into the ground, the friction doesn't grow with how hard it hits. It comes out next to nothing, so wrecks keep bouncing and sliding on instead of digging in. `RR_bikeGroundContacts`

### Your rider spins his own way (likely)
A rider who comes off a leaning bike should keep turning the way the bike did. The game mixes up two directions there, so he starts to tumble differently. `RR_bikeRiderGetOff`

### Loose bikes are weapons
A bike without its rider still hits everybody in its way, and so does the rider. If they bring somebody down, that one's bike and body come loose too. The [rap sheet](rap-sheet.md#chains) follows such a chain back to the one who started it.

## The slower, the wilder

### One step for each picture
The game moves everything one step for each picture it draws. When a lot is going on it draws fewer pictures, so each step gets longer, up to a sixteenth of a second. A push that lasts one step then pushes for longer. `RR_frameDtSmooth`

### Slowdown makes bigger launches
Half of our test races ran at 17 steps a second and half at 25. After touching something, riders were thrown more than 20 metres up 57 times at 17 steps, and 22 times at 25. So the busier the road, the wilder the crashes, just when there is the most to crash into.

## The most chaos you can get

### What fits on the road
There is room for 14 riders, cops included, 20 vehicles and 20 pedestrians at the same time. Without the Expansion Pak it is 8 vehicles and 8 pedestrians. Riders and their bikes come apart, so 14 riders can turn into 28 things flying about. `g_racers`

### In the Big Game
Look for level 5. [Marathon](traffic.md#how-many-there-are) has the most traffic with about 310 vehicles, Wrecking Machine the most [pedestrians](pedestrians.md#how-many-there-are) with about 49, and [Beat Down](cops.md#beat-down-is-the-cop-race) the most cops.

### In Thrash mode
You choose the traffic, the pedestrians and the cops yourself, but you can't have the most of everything at once. The pages on [traffic](traffic.md#thrash-mode-is-different), [pedestrians](pedestrians.md#in-thrash-mode-you-choose) and [cops](cops.md#your-setting-decides) show what each choice brings.
