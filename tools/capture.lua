-- MAME autoboot script for `mise run capture`: dumps the game's RAM after
-- every emulated frame, as the reference for parity checks (ADR 0005).
--
-- Environment:
--   CAPTURE_DIR   directory to write to; must exist
--   CAPTURE_LAST  last frame to dump; MAME exits after it
--
-- After frame n (counted from 1 at power-on) it writes CAPTURE_DIR/<n>.bin:
-- these ranges of the main 68000's address space, back to back, in address
-- order. Each byte sits at its 68000 address, so words are big-endian, as in
-- ADR 0003's flat arrays. A range starts in the file at its offset below.
--
--   offset   size     68000 range        contents
--   0x00000  0x00800  $088000-$0887FF    palette
--   0x00800  0x02000  $08C000-$08DFFF    sprite RAM (MAME's objectram)
--   0x02800  0x0C000  $090000-$09BFFF    scroll RAM, layers 1, 2, 3
--   0x0E800  0x10000  $0F0000-$0FFFFF    work RAM
--   total    0x1E800

local ranges = {
	{ 0x088000, 0x0887ff },
	{ 0x08c000, 0x08dfff },
	{ 0x090000, 0x09bfff },
	{ 0x0f0000, 0x0fffff },
}

local dir = assert(os.getenv("CAPTURE_DIR"), "CAPTURE_DIR not set")
local last = assert(tonumber(os.getenv("CAPTURE_LAST")), "CAPTURE_LAST not a number")
local space = manager.machine.devices[":maincpu"].spaces["program"]
local frame = 0

-- the subscription must stay referenced, or it is collected and unhooked
capture_hook = emu.add_machine_frame_notifier(function()
	frame = frame + 1
	local f = assert(io.open(dir .. "/" .. frame .. ".bin", "wb"))
	for _, r in ipairs(ranges) do
		f:write(space:read_range(r[1], r[2], 8))
	end
	f:close()
	if frame == last then
		manager.machine:exit()
	end
end)
