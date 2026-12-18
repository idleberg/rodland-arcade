-- MAME autoboot script for `mise run capture`: writes a run's reference
-- (ADR 0007) and its input log, from a replayed recording or, without one,
-- from a run with no input.
--
-- Environment:
--   CAPTURE_DIR   the reference directory; must exist
--   CAPTURE_LAST  last frame to dump
--   CAPTURE_RUN   the run's name, for the log's header
--   CAPTURE_LOG   the input log to write; its SHOT lines are kept
--
-- A frame is one pass of line 240, counted from 1 at power-on. MAME's frame
-- notifier fires there, before IRQ 2, and that's where frame n is dumped.
-- Frame n's events are those between its dump and the next.
--
-- ram.bin: per frame, these ranges of the main 68000's address space, back to
-- back. Frame n starts at (n - 1) * 0x1E800. Each byte is at its 68000
-- address, so words are big-endian, as in ADR 0003's flat memory.
--
--   offset   size     68000 range        contents
--   0x00000  0x00800  $088000-$0887FF    palette
--   0x00800  0x02000  $08E000-$08FFFF    OBJ RAM (MAME also maps it at $08C000)
--   0x02800  0x0C000  $090000-$09BFFF    scroll RAM, layers 1, 2, 3
--   0x0E800  0x10000  $0F0000-$0FFFFF    work RAM
--   total    0x1E800
--
-- snd.bin: per frame, the sound 68000's RAM, $0E0000-$0EFFFF, 0x10000 bytes.
--
-- trace.txt: one line per frame, "-" where there's nothing:
--   frame irq_pc irq_usp irq_cycle wait_cycle wait_caller echo...
--   irq_*        where IRQ 2 interrupted the main program, and the cycle of
--                its flag write, counted from the frame's line 240
--   wait_*       the cycle of the wait_vblank entry, and its jsr
--   echo         each $80008 read in order, as runs: value*count
--
-- shot_<n>.png: the screen at frame n's dump, for each "SHOT n" in the log.
--
-- The input log: a header (mame, run, dsw), the SHOT lines, then per frame the
-- raw SYSTEM, P1 and P2 words as frame n's IRQ 2 reads them. A read tap checks
-- that every read of them in frame n returns line n; else the capture writes
-- error.txt and stops.

local CPU_HZ = 6000000
local VBLANK_FLAG = 0x0f0010

local ranges = {
	{ 0x088000, 0x0887ff },
	{ 0x08e000, 0x08ffff },
	{ 0x090000, 0x09bfff },
	{ 0x0f0000, 0x0fffff },
}

local dir = assert(os.getenv("CAPTURE_DIR"), "CAPTURE_DIR not set")
local last = assert(tonumber(os.getenv("CAPTURE_LAST")), "CAPTURE_LAST not a number")
local run = assert(os.getenv("CAPTURE_RUN"), "CAPTURE_RUN not set")
local logpath = assert(os.getenv("CAPTURE_LOG"), "CAPTURE_LOG not set")

local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local space = cpu.spaces["program"]
local sound = machine.devices[":audiocpu"].spaces["program"]
local ports = machine.ioport.ports

-- the SHOT lines, kept from the log this run last wrote
local shots, shotlines = {}, {}
local old = io.open(logpath, "r")
if old then
	for line in old:lines() do
		local n = line:match("^SHOT (%d+)")
		if n then
			shots[tonumber(n)] = true
			shotlines[#shotlines + 1] = line
		end
	end
	old:close()
end

local ram = assert(io.open(dir .. "/ram.bin", "wb"))
local snd = assert(io.open(dir .. "/snd.bin", "wb"))
local trace = assert(io.open(dir .. "/trace.txt", "w"))
local log = assert(io.open(logpath, "w"))
trace:write("# frame irq_pc irq_usp irq_cycle wait_cycle wait_caller echo...\n")
log:write("# rodland input log (ADR 0007): SYSTEM P1 P2 per frame, from frame 1\n")
log:write(string.format("mame %s\nrun %s\ndsw %04X\n", emu.app_version(), run, ports[":DSW"]:read() & 0xffff))
for _, line in ipairs(shotlines) do
	log:write(line .. "\n")
end

local frame = 0
local t0 -- the time of this frame's line 240
local inputs -- this frame's SYSTEM, P1, P2
local ev -- this frame's events
local failed = false

local function cycle()
	return math.floor((machine.time:as_double() - t0) * CPU_HZ + 0.5)
end

local function fail(msg)
	if failed then
		return
	end
	failed = true
	local f = io.open(dir .. "/error.txt", "w")
	f:write(msg .. "\n")
	f:close()
end

local function hex(v)
	return v and string.format("%06X", v) or "-"
end

local function flush()
	local echo = {}
	for _, r in ipairs(ev.echo) do
		echo[#echo + 1] = string.format("%04X*%d", r[1], r[2])
	end
	trace:write(string.format("%d %s %s %s %s %s%s\n", frame, hex(ev.irq_pc), hex(ev.irq_usp),
		ev.irq_cycle or "-", ev.wait_cycle or "-", hex(ev.wait_caller),
		#echo > 0 and " " .. table.concat(echo, " ") or ""))
end

-- taps and the notifier must stay referenced, or they're collected and unhooked;
-- an error inside a tap unhooks it silently, so taps only record

capture_flag_tap = space:install_write_tap(VBLANK_FLAG, VBLANK_FLAG + 1, "flag", function(offset, data, mask)
	if not ev then
		return
	end
	local pc = cpu.state["CURPC"].value
	if pc == 0x000420 then -- irq2_handler: interrupted PC above the pushed SR
		ev.irq_pc = space:read_u32(cpu.state["SP"].value + 2)
		ev.irq_usp = cpu.state["USP"].value
		ev.irq_cycle = cycle()
	elseif pc == 0x00071e then -- wait_vblank's clr: the caller's jsr abs.l
		ev.wait_caller = space:read_u32(cpu.state["USP"].value) - 6
		ev.wait_cycle = cycle()
	end
end)

capture_input_tap = space:install_read_tap(0x080000, 0x080005, "inputs", function(offset, data, mask)
	if inputs then
		local want = inputs[(offset - 0x080000) // 2 + 1]
		if data & mask ~= want & mask then
			fail(string.format("capture: frame %d read $%04X from $%06X, but its log line has $%04X",
				frame, data & mask, offset, want))
		end
	end
end)

capture_echo_tap = space:install_read_tap(0x080008, 0x080009, "echo", function(offset, data, mask)
	if ev then
		local v, runs = data & 0xffff, ev.echo
		if #runs > 0 and runs[#runs][1] == v then
			runs[#runs][2] = runs[#runs][2] + 1
		else
			runs[#runs + 1] = { v, 1 }
		end
	end
end)

capture_hook = emu.add_machine_frame_notifier(function()
	if ev then
		flush()
	end
	if failed or frame == last then
		ram:close()
		snd:close()
		trace:close()
		log:close()
		machine:exit()
		return
	end
	frame = frame + 1
	t0 = machine.time:as_double()
	ev = { echo = {} }
	for _, r in ipairs(ranges) do
		ram:write(space:read_range(r[1], r[2], 8))
	end
	snd:write(sound:read_range(0x0e0000, 0x0effff, 8))
	inputs = { ports[":SYSTEM"]:read() & 0xffff, ports[":P1"]:read() & 0xffff, ports[":P2"]:read() & 0xffff }
	log:write(string.format("%04X %04X %04X\n", inputs[1], inputs[2], inputs[3]))
	if shots[frame] then
		machine.video:snapshot()
		os.rename(dir .. "/shot.png", string.format("%s/shot_%d.png", dir, frame))
	end
end)
