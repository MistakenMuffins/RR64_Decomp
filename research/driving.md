# Driving and wheelies

Why does a rider suddenly pull a wheelie and sail over a car? How do the others find their way through traffic, and what do they do when they get stuck? The computer riders press the same buttons as you do, and the code shows when.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## Wheelies over cars

### They don't see that car
It looks like showing off, but it isn't. Each rider has certain vehicles that he never dodges. To his steering they aren't there. If one of them is about to be hit, he pulls a wheelie at the last moment and the bike hops over it. `RR_cpuAvoidTraffic`

### Which cars are his
Every vehicle gets a number when it appears, and the numbers count up. In most races each rider ignores one vehicle in 30, always the ones whose number fits his own. There are no dice in it, and no mood. `RR_cpuAvoidTraffic`

### The last three quarters of a second
He presses the wheelie button when the vehicle is less than 0.75 seconds away and he is roughly in line with it. If he isn't in line, he just rides past. The line is drawn wider than the vehicle, so now and then he pulls a wheelie beside a car that he would have missed anyway. `RR_cpuAvoidTraffic`

### Who does it most

| They ignore | Riders |
|---|---|
| 1 in 22 | Best rider of each gang in level 1, and the level 1 cops |
| 1 in 25 | Second best of each gang in levels 2, 3 and 4 |
| 1 in 40 | Third best and below in level 2 |
| 1 in 30 | Everybody else |

`g_drive_styles`

### The only reason for a wheelie
Computer riders never wheelie to attack, to taunt or for fun. They don't do it for things standing in the road either, nor in the first 100 metres of a race.

### You can do it too
The hop is the same for everybody. You need more than 6 metres a second (13 mph) to start a wheelie, and the front wheel has to be up when you hit the vehicle. Being in the air already works as well. The bike is then thrown almost straight up, and the faster you run into the vehicle, the higher it goes. `RR_bikeCanHopOver`, `RR_bikeHitVehicle`

### Some are too tall
A vehicle can be hopped over if it is less than 2.05 metres tall, or if its top is no more than 1.6 metres above the middle of your bike. With anything taller you hit the side. The computer riders don't check this, so they wheelie straight into tall ones too. `RR_bikeHitVehicle`

## Finding a way through

### A line of their own
Each rider picks a random place across the road and stays there for 15 to 25 seconds, then picks another. He leaves it to dodge something or to [come closer to somebody](fighting.md#coming-closer). `RR_cpuDrive`, `RR_cpuPickOffset`

### Blind for 100 metres
For the first 100 metres everybody keeps the line he had on the grid. In that time the riders look at no traffic at all. `RR_cpuPickOffset`

### Looking for a gap
After that, a rider looks at the vehicles he will reach within 2.25 seconds, up to four of them, and at the obstacles he will reach within 1.5 seconds. Whatever is in the way cuts a strip out of the road, and he steers for the nearest gap that is left. While he dodges he steers up to four times as hard as usual. `RR_cpuAvoidTraffic`, `RR_cpuPickGap`

### They give cars too much room
The strip for a vehicle is [wider than it should be](bugs.md#they-keep-too-far-away-from-cars), most likely by mistake. So riders swerve further than they need to, and sometimes see no gap where there is one.

### They don't dodge people
Only vehicles and fixed things beside or on the road count as in the way. Pedestrians and crashed bikes aren't looked at. `RR_cpuAvoidTraffic`, `RR_obstacleAdd`

## Bends and grip

### Better tyres than yours
Computer riders ride on the same kinds of tyre as you, but theirs grip a little better:

| Level 1 | Level 2 | Level 3 | Level 4 | Level 5 |
|---|---|---|---|---|
| 2–5% | 2–4% | 2–4% | 4% | 6% |

`RR_cpuReset`, `g_drive_styles`

### Sharper steering
The level also decides how hard a rider pulls back to his line. The best rider of a gang steers with a strength of 600 in levels 1 to 3, 800 in level 4 and 1600 in level 5. The last of each gang stays at 400, even in level 5, except in level 4 where he has 600. `g_drive_styles`

### Braking for bends
A rider looks at the bends ahead, as far as he would need to brake down to 35 mph, and brakes for the first one that is too tight for his speed. A slip in the sum makes him [brake too early](bugs.md#they-brake-too-early-for-bends). `RR_cpuSetThrottle`

### When the tyres let go
If both wheels run short of grip, he straightens up bit by bit until they hold again. `RR_cpuDrive`

## Stuck, crashed and put back

### Crashing on purpose
A rider who is off the road and its shoulders, and slower than 25 mph, is checked every 64 frames. After three such checks he crashes himself, because a crash gets him put back on the road. `RR_cpuIsStuck`

### Back on the road
You and the computer riders are put back 5 seconds after a crash, after 10 seconds in the air, or deep in water. For you, holding the taunt button after a crash makes it take longer. Computer riders are also put back after 4 seconds off the course. That goes for you only in races with several players that aren't on a circuit. `RR_racerCheckRespawn`

### A free ride forward
You aren't put back where you crashed, but further along. The leader gets a tenth of the top speed for each second since the crash, everybody else almost half of it. The next racer ahead sets a limit, so as a rule you don't land in front of him. You also start faster the further back you are, 3.5 metres a second for each place. `RR_racerPutBackDist`, `RR_racerPutBackSpeed`

## On the grid

### They rev along with you
In level 1 the riders on the grid copy your engine. Rev yours before the start and they all rev along. In the other levels they don't. `RR_cpuWaitControls`
