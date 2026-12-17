# Rod-Land arcade port

A native port of the arcade Rod-Land, translated routine by routine from the original 68000 program. Terms follow the Amiga port's where the concept is the same.

## Language

### Time

**Frame**:
One vertical blank, about 56 per second, marked by the main CPU's level 2 interrupt. Frames always advance, whether or not the game logic keeps up.
_Avoid_: tick, vblank count

**Tick**:
One pass of a scene loop: wait for the next frame, update the sound, run one step of game logic. Normally one per frame.
_Avoid_: frame, step

**Slowdown**:
When a tick doesn't finish within its frame, so it takes two frames and the game runs at half speed until the load drops.
_Avoid_: lag, frame drop
