# Little-known tricks

Some buttons do more than you'd think: stay down after a crash, start in a wheelie, hit people before the race begins. All of these are in the code, and most are easy to try.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## After a crash

### Hold L to stay down
Normally you are put back on the road five seconds after a crash. Hold L and you aren't, for as long as you like. Let go and it happens at once. `RR_racerCheckRespawn`, `RR_bikeApplyControls`

### What it is good for
If that crash was the last one your bike could take, you are only wrecked when you are put back. While you hold L the race isn't over yet. If your bike slides over a repair in the meantime, [you are saved](bike-health.md#saved-while-lying-down). Getting busted waits just the same. `RR_racerCheckRespawn`

### What it can't stop
Water, falling off the edge of the world and ten seconds in the air put you back all the same. `RR_racerCheckRespawn`

### Pick a weapon lying down
C-Up still changes your weapon while you are on the ground, so you can come back with the right one in hand. `RR_bikeApplyControls`

## At the start

### Hold A for a wheelie start
You don't have to hit A at the right moment. Hold it on the grid along with Z, and the front wheel comes up by itself as soon as you pass 13 mph. `RR_bikeApplyControls`

### And it pays
In a wheelie the engine gives 15% more power, and as long as the front wheel is up you can [hop over a car](driving.md#you-can-do-it-too). `RR_bikeEngineTorque`

### Hit them before the race
The C buttons already work during the countdown. You can swing at whoever stands next to you before anybody has moved, and change your weapon. The countdown lasts about two and a half seconds. Steering and leaning are off. `RR_racerControlsAtStart`

### Start your engine early
The engine takes a second to start. It begins when you touch the throttle, or after a second by itself. So press Z right away if you want to rev. In level 1 [the others join in](driving.md#they-rev-along-with-you). `RR_bikeUpdateState`

## On the road

### B brakes too
Both R and B are the brake. `g_buttons_brake`

### Steer in the air
In a jump the stick tilts the bike up to 38 degrees forward, back and to the sides. That is how you land on your wheels, and the way into a flip. `RR_racerPlayerControls`

### Weight in the stick
The stick does nothing for the first 5 of its steps and gives everything from 55 on. An original stick goes to about 80, so you never have to push it all the way. `RR_racerPlayerControls`

### Steal with your bare hands
Select your fists and punch into somebody's swing, and [his weapon is yours](weapons.md#punch-into-his-swing).

### Taunt with a weapon
L waves your weapon, in one of four ways. Which one depends on the exact moment you press it. It needs a [weapon you swing](weapons.md#nothing-to-wave). As a cop you shout instead. `RR_riderAttackControls`

## After the finish

### Keep hitting
Once you cross the line the bike rolls out on its own, but the C buttons, the weapon change and L still work. So you can still knock down those who come in behind you. `RR_racerControlsRollOut`

### Two ways to celebrate
With one player, the first two riders home cheer. The last one gets a different pose. Throw a punch and the pose ends. `RR_raceTick`, `RR_riderAttackControls`

## In the menus

### Move the camera
In the pause menu's camera page, C-Up and C-Down tilt the camera, and C-Left and C-Right move it from half to one and a half times the normal distance. Z puts the camera back, [but not quite](bugs.md#the-camera-stays-tilted). `RR_cameraButtons`, `RR_cameraResetZoom`

### Another view of the demo
Leave the title alone and a race starts by itself. Press any button but Start and the camera changes. `RR_attractRacePost`
