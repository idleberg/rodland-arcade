# Draw through a minimal model of the Mega System 1 video hardware

The port renders through a small model of the MS1-A video: three scroll layers (tilemaps with per-layer scroll and tile size), the sprite list and the priority PROM, read from the emulated video RAM. Translated routines keep writing video RAM as the original does, so pixel-exact output follows without re-deriving each draw routine at a higher level. It isn't a board emulator. There's no raster timing, and modes the game never sets aren't implemented. The frame is composed once per vblank, when it's presented.
