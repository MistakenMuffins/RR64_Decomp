# Bugs and unused content

Road Rash 64 left the shop with mistakes in its code, and with things that no player ever saw. The decompiled source marks 179 places where the code does something that was probably not meant. Most of them do nothing you would notice. These are the ones worth knowing.

**Likely** means that it is probably a mistake, but the code can't prove it. All of this comes from the code of the USA v1.0 cartridge, and what you can see of it in a race matches many years of playing the game. The boxed names under each entry lead to the code itself.

## On the road

### The wheelie pose that never shows
Riders have a pose of their own for wheelies. The game works it out, then mixes it in with the strength of the wrong timer: the one for being in the air, which is zero at that moment. So the pose is there and never seen. `RR_ridersAnimate`

### Sparks at the other end of the world
When a bike slides along on its body, sparks and debris should fly from it. The code hands over the distance from the bike instead of the place, so they fly up near the middle of the map. `RR_bikeGroundContacts`

### Put back in front of somebody
Before a rider is put back on the road, the game wants to look whether another one is coming from behind. The test can never be true, so nobody looks, and you can land right in front of a rider. `RR_racerPutBack`

### A jammed wheel comes free twice as fast (likely)
Two functions both count the time of a jammed wheel. It lasts 3.5 seconds instead of 7, or 1.5 instead of 3 once the wheel stands. `RR_bikeWheelUpdateState`

### Dust and sparks lean to one side (likely)
Particles should spread out in a cone. The random numbers only go from 0 to 1, never below, so all of them drift to the same side. `RR_emitterClear`

## Computer riders and cops

### They forget to hit back
A rider who gets bumped or hit should decide about revenge sooner. The code writes that down for the wrong rider, so nothing happens until the next normal decision, up to 15 seconds later. `RR_grudgeBump`, `RR_grudgeAttack`, `RR_grudgeHit`

### Riders ahead of you are always slowed
With one player, riders ahead should be left alone while you go at a normal speed. The test asks for a speed that is below one limit and above a higher one, which can't be. So they are always held back. `RR_racerRubberBand`

### They brake too early for bends (likely)
The sum for the speed that has to go before a bend always gives too much. Computer riders brake earlier and harder than they need to. `RR_cpuSetThrottle`

### They keep too far away from cars (likely)
A vehicle's whole width is added on each side of it, not half. Riders swerve wider than needed, and see no gap where there is one. `RR_cpuAvoidTraffic`

### Police cars that do nothing
A line of code should keep police cars out of the ordinary traffic. It looks at the number too early and never finds one. So one vehicle in 44 is a police car that just drives along and chases nobody. `RR_instAddTraffic`

### Police cars that never stop chasing (likely)
When a police car's time is up, nothing sends it back to its lane. It goes on overtaking with its siren, at 50 metres a second (112 mph). `RR_trafficUpdate`

## Split screen and several players

### Wheels turn too fast
The wheels are turned once for the frame, and then again for each view. On a split screen they spin two to five times too fast. The same skid marks are laid again too, which makes the trails shorter. `RR_raceRender`

### Four players, wrong skies
With four views, three of them draw their sky across the whole bottom half of the screen, over each other. The top right view gets a piece of the first player's sky. `RR_skyDraw`

### A deathmatch can miss its end (likely)
The race ends when the best score is exactly the goal. Two points at the same moment can jump over it, and then it doesn't end by itself. Tag has the same mistake. `RR_raceIsOver`

## Menus, cheats and saves

### Cheat codes work from the middle
The game keeps your last buttons in a ring and looks for the code from every place in it. So a code also works if you enter its last part first and its first part after that. `RR_cheatInput`

### One cheat blocks the others (likely)
On the race setup only the first active cheat in a list counts. With Cop Mode on, the codes for Insanity and for scooters unlock nothing. `RR_raceSetupRender`

### The music stays silent
Open the pause menu, go to the camera page and press Start there. It is the only way out of the menu that forgets to fade the music in again. `RR_pauseMenuRender`

### The camera stays tilted
Z on the camera page restores the default. It puts back the zoom and the height, but not the direction, which stays tilted until you press C up or down again. `RR_cameraResetZoom`

### "Game Saved!" is never shown
The message is written, but the part that draws it only runs when there is an error with the Controller Pak. "Save Cancelled" is lost the same way. `RR_levelMenuRender`

### A good save can be deleted
When the game looks through the Controller Pak, it checks a slot before it copies the file into it. So it checks the file from the time before. A damaged file can be loaded, and a good game saved over it is deleted by a later check. `RR_pakScan`

### The gangs' words
The menu picks "Rejoin" or "Switch" where they fit, then always shows "Join" and "Go Solo". And the Rumblers' line lacks its closing quotation mark. `RR_bikeShopRender`

### Unplug controller 1 and all are gone (likely)
Once the first controller has been away for a moment, the game never looks whether it is back. No controller works until the power is switched off. `RR_padRead`

## After a very long time

### 24 hours
The game's clock starts again after a day. Not everything that remembers a time is put back with it: if you ride as a cop, he doesn't shout any more. `RR_gameStateTick`

### One in 33 million
The random numbers have a rare case where the result is one higher than allowed. Whatever is being picked from a list is then taken from behind its end. `RR_randF`

## Unused content

### Riders that never were
Each computer rider has a number for the way he fights, drives and keeps his pace. Five ways to fight, one to drive and one to keep pace belong to nobody. One of those for fighting is broken: its numbers are one place off. `src/ai/fight_styles.c`, `src/ai/drive_styles.c`, `src/ai/pace_styles.c`

### The developers' names
Two lists that nothing reads give away what things were called during the work. The kinds of races are `NULL`, `BIG_GAME_0` to `BIG_GAME_4`, `Vespa`, `Rocket` and `Cop`. The gangs are `NUL`, `SA`, `SB`, `CA`, `CB`, `LS`, `LC`, `CP` and `OT`. `s_race_type_names`, `s_gang_names`

### Ten route files
The routes once had files of their own, `race0.nav` to `race9.nav`. In the finished game all are in one file, and only the names are left. `s_route_file_names`

### Statistics nobody sees
The game counts your races, how often you were busted and wrecked, your time in all races, and your consolation prizes. All of it is saved on the Controller Pak, and no screen ever shows it. `src/race/race.h`

### Back to the title
After 45 seconds without a button the game could go back to the title by itself. The code is complete, but the switch for it is never turned on. `RR_gameStateTick`

### Messages never shown
"Controller PAK File Invalid", "A-Button to Refresh", "Error Erasing Game Note" and "A-Button to continue" are in the game, and nothing shows them. `src/menu/save.c`, `src/menu/frontend.c`

### A sound without a use
Next to the sounds for choosing a weapon there is one more, with a function that plays it. Nothing calls that function. `RR_sfxSelectUnused`

### Next song
There is a function that skips to the next song. No button and no menu uses it. `RR_musicNext`
