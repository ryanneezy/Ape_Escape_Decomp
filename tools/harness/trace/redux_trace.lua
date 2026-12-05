-- redux_trace.lua: record a per-tick state trace from the ORIGINAL game running in PCSX-Redux.
--
-- The trace is the oracle the native port is diffed against (tools/harness/trace/trace_diff.py).
-- Output: one JSON object per game tick, JSONL, same schema as the native tracer:
--   {"tick":N,"vblank":V,"f":{"game.room":3,...},"h":{"overlay_slot":"9f3a..."}}
--
-- How to run (task T04 sets this up and records the exact command in docs/TESTING.md):
--   pcsx-redux -run -iso "build/Recomp Ape Escape (Europe)/....cue" -dofile tools/harness/trace/redux_trace.lua
--   Environment: APE_TRACE_OUT=traces/redux_demo1.jsonl  APE_TRACE_TICKS=3000
--
-- API STATUS (T04): PCSX.getMemPtr, PCSX.Events.createEventListener, "GPU::Vsync", PCSX.quit are the
-- names from the Redux Lua reference. T04 verified all game-state addresses and ram_hash ranges against
-- include/game.h and include/player.h (all correct). The Lua API names themselves need runtime verification
-- once Redux is installed (T04 step 1/4 blocked on Redux install). Tick detection: we watch the
-- flip-pending flag the game's own vsync callback clears (Gfx_VSyncFlip_8005DE24), so one record = one
-- game tick, as on the native side.

local ffi = require("ffi")

local OUT = os.getenv("APE_TRACE_OUT") or "redux_trace.jsonl"
local MAX_TICKS = tonumber(os.getenv("APE_TRACE_TICKS") or "3000")
local SPEC = os.getenv("APE_TRACE_SPEC") or "tools/harness/trace/trace_fields.json"

-- minimal JSON reader for the spec (flat, trusted, our own file)
local function read_file(p) local f = assert(io.open(p, "rb")); local s = f:read("*a"); f:close(); return s end
local spec_txt = read_file(SPEC)
local fields, hashes = {}, {}
for obj in spec_txt:gmatch('{%s*"name"[^}]-}') do
  local name = obj:match('"name"%s*:%s*"([^"]+)"')
  local addr = obj:match('"addr"%s*:%s*"(0x%x+)"')
  local typ  = obj:match('"type"%s*:%s*"(%w+)"')
  local from = obj:match('"from"%s*:%s*"(0x%x+)"')
  local to   = obj:match('"to"%s*:%s*"(0x%x+)"')
  if addr then fields[#fields + 1] = {name = name, addr = tonumber(addr), type = typ}
  elseif from then hashes[#hashes + 1] = {name = name, from = tonumber(from), to = tonumber(to)} end
end

local mem = ffi.cast("uint8_t*", PCSX.getMemPtr())
local function off(a) return bit.band(a, 0x1FFFFF) end
local readers = {
  u8  = function(a) return ffi.cast("uint8_t*",  mem + off(a))[0] end,
  s8  = function(a) return ffi.cast("int8_t*",   mem + off(a))[0] end,
  u16 = function(a) return ffi.cast("uint16_t*", mem + off(a))[0] end,
  s16 = function(a) return ffi.cast("int16_t*",  mem + off(a))[0] end,
  u32 = function(a) return tonumber(ffi.cast("uint32_t*", mem + off(a))[0]) end,
  s32 = function(a) return tonumber(ffi.cast("int32_t*",  mem + off(a))[0]) end,
}

-- FNV-1a over 32-bit words; must match port/src/debug/state_trace.c
local function fnv_words(from, to)
  -- 0x01000193 = 2^24 + 0x193, so h*prime mod 2^32 = h*0x193 + (h << 24), both exact in a double
  local h = bit.tobit(0x811C9DC5)
  local p = ffi.cast("uint32_t*", mem + off(from))
  for i = 0, (to - from) / 4 - 1 do
    h = bit.bxor(h, tonumber(p[i]))
    local u = h % 0x100000000          -- as unsigned
    h = bit.tobit(u * 0x193 + bit.lshift(h, 24))
  end
  return bit.tohex(h)
end

-- D_800B9880_vsyncFlip is struct FlipQueue { u16 vsyncCount; u16 pending; s32 drawEnv, dispEnv, ot, ot2; }
-- (src/game/core/game.c), so `pending` is the u16 at +2.
local VSYNC_FLIP_PENDING = 0x800B9882
local out = assert(io.open(OUT, "w"))
local tick, vblank, last_pending = 0, 0, 0

local function record()
  local parts = {}
  for _, fd in ipairs(fields) do
    parts[#parts + 1] = string.format('"%s":%d', fd.name, readers[fd.type](fd.addr))
  end
  local hp = {}
  for _, hd in ipairs(hashes) do hp[#hp + 1] = string.format('"%s":"%s"', hd.name, fnv_words(hd.from, hd.to)) end
  out:write(string.format('{"tick":%d,"vblank":%d,"f":{%s},"h":{%s}}\n', tick, vblank,
    table.concat(parts, ","), table.concat(hp, ",")))
end

-- keep a reference so the listener is not collected
APE_TRACE_LISTENER = PCSX.Events.createEventListener("GPU::Vsync", function()
  vblank = vblank + 1
  local pending = readers.u16(VSYNC_FLIP_PENDING)
  -- a tick ends when the queued flip is applied (pending goes 1 -> 0)
  if last_pending ~= 0 and pending == 0 then
    tick = tick + 1
    record()
    if tick >= MAX_TICKS then out:close(); PCSX.quit() end
  end
  last_pending = pending
end)
