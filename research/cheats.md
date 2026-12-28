# Cheat codes

Every cheat code in Road Rash 64, what each one really does, and why some of them seem to do nothing. The game has fifteen, and this is the whole list.

All of this comes from the code of the USA v1.0 cartridge, and nearly all of it matches what many years of playing the game have shown. The boxed names under each entry lead to the code itself.

## How to enter them

### Where
Use the first controller, on the main menu or on the race setup screen. Press the eight buttons one after another. A sound tells you that it worked. There is no time limit. `RR_cheatInput`

### On until you switch the power off
A cheat can't be turned off again. Entering it a second time does nothing. `RR_cheatInput`

### Start wherever you like
A code [also works from the middle](bugs.md#cheat-codes-work-from-the-middle): its last buttons first, then its first ones.

## The codes

### Levels, bikes and modes
The arrows are the C buttons. These count for Thrash mode and for the races with several players. They don't move you up in the Big Game. The last three open levels 2 to 5 as well.

| Code | Unlocks |
|---|---|
| C↑ C↑ L C↓ Z L Z C↑ | Everything |
| R C→ Z R L C↑ C← C↑ | Level 2 |
| R C→ C→ C→ R C← C↓ Z | Levels 2, 3 |
| R C← C→ C↓ C→ C→ C← C← | Levels 2–4 |
| Z C→ C↓ C← C→ C→ Z L | Levels 2–5 |
| C↓ C→ C↑ C← Z Z L C← | Scooters |
| C↑ C← C← C→ L R C↓ Z | Insanity |
| Z C← C↓ C← Z L R C↓ | Cop Mode |

`g_cheat_codes`, `RR_levelUnlock`, `RR_raceSetupRender`

### In the race

| Code | What it does |
|---|---|
| C↑ C↑ C↑ C↑ C↓ L C← Z | All weapons |
| L L L L R R R R | Double damage |
| L L R R L C↑ C→ Z | Quad damage |
| R C→ R C→ L C← L C← | Mostly cops |

`g_cheat_codes`

### For the developers

| Code | What it does |
|---|---|
| C↑ C↓ C← C→ Z R L R | Position |
| C→ C→ C← C← L Z C← C↑ | Debug bars |
| Z Z L L L L Z Z | Clean demo |

`g_cheat_codes`

## What they really do

### Damage counts for everybody
Double and quad damage aren't only for you. Every rider hits that much harder. If both are on, quad counts. `RR_raceGridSetup`, `RR_collideRiderRider`

### All weapons
In Thrash mode, and with several players, every player starts with one of each kind. The computer riders get nothing extra. `RR_raceGridSetup`

### All weapons hurts you in the Big Game
There the code does the opposite. You get no weapon you don't have, and of those you do have you are left with one each. The game then keeps that for the next race, so your spare ones are gone for good. The programmer took the smaller of two numbers where the larger was meant. `RR_raceGridSetup`

### Mostly cops
All but two of the racers become cops. It is for Thrash mode with one player, and there is [more about it](cops.md#the-cheat-for-mostly-cops) on the cops page. `RR_raceSetupSingle`

### Cop outfits
With Cop Mode on, you can also pick the cops' looks for your own rider, in any race. `RR_raceSetupRender`

### Your position
Two red numbers appear at the top of the screen while you race. They are your place on the [one big map](map.md), in metres from its middle. It works with one or two players.

### The debug bars
Coloured bars show how much memory is in use and how long each picture takes to draw. The developers used them to see what slows the game down. `RR_renderThread`

### No "Press Start"
This hides the words over the race that runs by itself when you leave the game alone. Most likely it was made for filming. `RR_attractRacePost`

## Why some do nothing

### One blocks the others (likely)
Only one of the codes for levels and bikes counts at a time. With Cop Mode on, Insanity and scooters stay locked, and with Insanity on, scooters do. If you want all of it, use the code for everything. `RR_raceSetupRender`

## Codes the game gives you

### A code with every level
Reach a new level in the Big Game, and the code for it is on the "Welcome to Level" screen. `RR_levelWelcomeRender`

### The last one depends on your first gang
Finish the Big Game and you get one more code, and what it unlocks is open right away. Which one it is goes by the first gang you ever joined:

| First gang | Code for |
|---|---|
| Thrashers | Insanity |
| Rumblers | Scooters |
| None | Cop Mode |

So to see all three from the game itself you have to finish it three times. `RR_codeRewardRender`

### The rest is never told
The codes for weapons, damage, cops, everything at once and the developers' three appear nowhere in the game.
