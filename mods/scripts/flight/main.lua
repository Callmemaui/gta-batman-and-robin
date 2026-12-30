-- Flight: jump, press jump again in the air, and fly. The poses are made for it: hover, cruise, climb, dive and boost.
-- Pad: left stick flies where the camera looks, A or cross up, B or circle down and to land, tapped twice to let go and fall, right trigger boost, tapped twice and held: through the sound barrier.
-- Keys: W A S D, space up, C down, shift boost.
local n = vh.native
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function try(name, ...) local ok, r = pcall(n, name, ...) if ok then return r end end
local CRUISE, BOOST, RISE, SOUND = 20, 60, 12, 343                       -- metres a second
local HOLD = {"INPUT_ATTACK", "INPUT_ATTACK2", "INPUT_MELEE_ATTACK", "INPUT_MELEE_ATTACK_LIGHT", "INPUT_MELEE_ATTACK_HEAVY", "INPUT_JUMP", "INPUT_COVER"}
for i, k in ipairs(HOLD) do HOLD[i] = vh.joaat(k) end
local atan2 = math.atan2 or math.atan
-- 64 bytes (or size) the game can write to. It writes vectors and entities with stores that need an address on 16 bytes, which a
-- vh.buffer does not promise, so the aligned part of one is used where that can be worked out and proven.
local function slot(size)
  local buf = vh.buffer((size or 64) + 32)
  local at = tonumber((string.format("%p", buf):gsub("^0[xX]", "")), 16)
  if at then
    buf:set_i64(0, 0x1122334455667788)
    if vh.mem_read(at + 8, 8) == string.pack("<i8", 0x1122334455667788) then
      local off = (-(at + 8)) % 16
      buf:set_i64(0, 0)
      return {buf = buf, off = off, arg = at + 8 + off}
    end
    buf:set_i64(0, 0)
  end
  return {buf = buf, off = 0, arg = buf}
end
local PROBE_RESULT = 0xAEF704E212175383        -- SHAPETEST::GET_SHAPE_TEST_RESULT
local hit, where, normal, what = slot(), slot(), slot(), slot()
-- The first wall, ground, vehicle or object between two points: how far, and which way it faces. nil when the way is free.
local function ray(ped, a, b)
  hit.buf:set_i32(hit.off, 0)
  local id = try("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", a, b, 1 + 2 + 16, ped, 7)
  if not id or id == 0 or try(PROBE_RESULT, id, hit.arg, where.arg, normal.arg, what.arg, false) ~= 2 or hit.buf:i32(hit.off) == 0 then return nil end
  local x, y, z = where.buf:f32(where.off), where.buf:f32(where.off + 4), where.buf:f32(where.off + 8)
  return math.sqrt((x - a.x) ^ 2 + (y - a.y) ^ 2 + (z - a.z) ^ 2),
    {x = normal.buf:f32(normal.off), y = normal.buf:f32(normal.off + 4), z = normal.buf:f32(normal.off + 8)}
end
local fly, was, air, mission = nil, true, 0, false
local aside                                                  -- only the copy in another mod ever steps aside
-- A character's handle as the emotes plugin wants it: its 16 bytes in hex.
local function code(e)
  local a, b = tostring(e):match("(%x+):(%x+)")
  if not a or #a ~= 16 or #b ~= 16 then return nil end
  local function turn(s) return (s:gsub("(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)", "%8%7%6%5%4%3%2%1"):lower()) end
  return turn(a) .. turn(b)
end
local function key(name) local ok, d = pcall(vh.key_down, name) return ok and d or false end
local function input()
  local p = vh.pad() or {}
  local function dead(v) v = v or 0 return math.abs(v) > 0.18 and v or 0 end
  local x, y = dead(p.lx), dead(p.ly)
  if x == 0 and y == 0 then x, y = (key("D") and 1 or 0) - (key("A") and 1 or 0), (key("W") and 1 or 0) - (key("S") and 1 or 0) end
  return {x = x, y = y, up = p.a or key("SPACE") or false, down = p.b or key("C") or false, boost = (p.rt or 0) > 0.4 or key("0x10") or false}
end
-- What is seen when the barrier breaks: a ring that runs outwards, and streaks past the edges while it lasts.
local function rings(f, now)
  local wide = 0.5625
  local age = f.boom and (now - f.boom) / 700
  if age and age < 1 then
    for k = 0, 1 do
      local rad, a = (age - k * 0.12) * 1.1, math.floor((1 - age) * (k == 0 and 210 or 110))
      if rad > 0 and a > 0 then
        for i = 0, 47 do
          local u, v = i / 48 * 2 * math.pi, (i + 1.1) / 48 * 2 * math.pi
          vh.draw.line(0.5 + math.cos(u) * rad * wide, 0.5 + math.sin(u) * rad, 0.5 + math.cos(v) * rad * wide, 0.5 + math.sin(v) * rad, 0.018 * (1 - age) + 0.002, 0xFFFFFF00 + a)
        end
      end
    end
    if age < 0.15 then vh.draw.rect(0, 0, 1, 1, 0xFFFFFF00 + math.floor((0.15 - age) / 0.15 * 90)) end
  end
  if f.fast then
    for _ = 1, 16 do
      local u, r = math.random() * 2 * math.pi, 0.42 + math.random() * 0.2
      vh.draw.line(0.5 + math.cos(u) * r * wide * 1.5, 0.5 + math.sin(u) * r, 0.5 + math.cos(u) * (r + 0.16) * wide * 1.5, 0.5 + math.sin(u) * (r + 0.16), 0.0015, 0xFFFFFF46)
    end
  end
end
local function shake(much)
  if not pcall(n, "CAM::SHAKE_GAMEPLAY_CAM", "JOLT_SHAKE", much) then try("CAM::SHAKE_GAMEPLAY_CAM", vh.joaat("JOLT_SHAKE"), much) end
  try("PAD::SET_CONTROL_SHAKE", 0, 500, 255)
end
local function ahead(f, on)                                  -- the city is loaded where he will be, not where he is
  if on then try("STREAMING::SET_FOCUS_POS_AND_VEL", {x = f.p.x + f.v.x * 0.7, y = f.p.y + f.v.y * 0.7, z = f.p.z + f.v.z * 0.7}, f.v)
  elseif f.focus then try("STREAMING::CLEAR_FOCUS") end
  f.focus = on
end
local function able(ped)
  return not (mission or try("ENTITY::IS_ENTITY_DEAD", ped) or try("PED::IS_PED_IN_ANY_VEHICLE", ped, true, false, false) or try("PED::IS_PED_RAGDOLL", ped)
    or try("PED::IS_PED_SWIMMING", ped) or try("PED::IS_PED_CLIMBING", ped) or try("ENTITY::IS_ENTITY_IN_WATER", ped))
end
local function body(ped, free)                               -- free: the game's own hold on the body off, or back on
  try("ENTITY::FREEZE_ENTITY_POSITION", ped, false)           -- not held: the game moves him between this script's turns
  try("ENTITY::SET_ENTITY_HAS_GRAVITY", ped, not free)
  try("PED::SET_PED_CAN_RAGDOLL", ped, not free)
  try("PED::SET_PED_CAN_HEAD_IK", ped, not free)
  try("PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS", ped, not free)
  try("PED::SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS", ped, not free)
  try("PED::SET_PED_CAN_PLAY_GESTURE_ANIMS", ped, not free, 0)
end
-- This script gets a turn only about 30 times a second, unevenly, while the picture is drawn far more often. Placing him
-- each turn made him hop. So he is given a speed and the game carries him. Where it will not, he is placed as before.
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function hold(f, on)
  f.placed = on
  try("ENTITY::FREEZE_ENTITY_POSITION", f.ped, on)
end
local function carried(f, real, dt, speed)                   -- is the game really moving him at the speed he was given?
  if f.placed then
    if f.cap and speed < f.cap * 0.7 then hold(f, false) vh.log("flight: slow again, the game carries him") end
    return
  end
  if f.from and f.sent > 8 and f.bumps == f.frombumps then f.asked, f.got, f.secs = f.asked + f.sent * dt, f.got + dist(real, f.from), f.secs + dt end
  if f.asked < 12 or f.secs < 0.25 then return end
  local share, most = f.got / f.asked, f.got / f.secs
  f.asked, f.got, f.secs = 0, 0, 0
  if share >= 0.6 then return end
  if most > 45 then f.cap = most else f.cap = nil end        -- a top speed of the game's own, or it does not carry him at all
  hold(f, true)
  f.p = {x = real.x, y = real.y, z = real.z}
  vh.log(string.format("flight: the game only gave %.0f%% of the speed (%.0f m/s), placing him instead", share * 100, most))
end
local function pose(f, clip, now)
  if f.clip == clip or now - f.since < 250 then return end
  f.clip, f.since = clip, now
  vh.emit("vi_emotes:pose", {cmd = "play", clip = clip, ped = f.code})
end
local function stop(why)
  local f = fly
  fly = nil
  ahead(f, false)
  if why ~= "warp" then vh.emit("vi_emotes:pose", {cmd = "stop", ped = f.code}) end
  if try("ENTITY::DOES_ENTITY_EXIST", f.ped) then
    body(f.ped, false)
    if why == "mod closed" or why == "warp" then try("ENTITY::SET_ENTITY_VELOCITY", f.ped, {x = 0, y = 0, z = 0}) end
    if why == "landed" then try("ENTITY::SET_ENTITY_VELOCITY", f.ped, {x = 0, y = 0, z = -0.5}) end
    if why == "let go" then                                   -- he keeps some of his way, and the rest is up to gravity
      local flat = math.sqrt(f.v.x ^ 2 + f.v.y ^ 2)
      local k = flat > 25 and 25 / flat or 1
      try("ENTITY::SET_ENTITY_VELOCITY", f.ped, {x = f.v.x * k, y = f.v.y * k, z = math.max(-20, math.min(f.v.z, 0) - 1)})
    end
    if why == "landed" or why == "let go" then try("TASK::CLEAR_PED_TASKS", f.ped, false, false) end
  end
  vh.log(string.format("flight: %s after %.0f s, fastest %.0f m/s", why, (vh.ticks() - f.start) / 1000, f.top))
end
local function start(ped)
  local c = code(ped)
  if not c then return end
  local p = n("ENTITY::GET_ENTITY_COORDS", ped, true)
  fly = {ped = ped, code = c, v = {x = 0, y = 0, z = 6}, since = -1000, start = vh.ticks(), top = 0, held = true, at = p, p = {x = p.x, y = p.y, z = p.z}, bumps = 0, walls = {}, look = 0, down = 0,
    placed = false, sent = 0, asked = 0, got = 0, secs = 0, frombumps = 0, turns = 0, slow = 0, since2 = vh.ticks()}
  body(ped, true)
  pose(fly, "fly_hover", vh.ticks())
  local under = ray(ped, p, {x = p.x, y = p.y, z = p.z - 400})
  fly.sees = under ~= nil                                    -- it must at least see the ground he just left
  vh.log("flight: took off, ground seen " .. (under and string.format("%.1f m below", under) or "NOT, so no boost"))
end
local function face(ped, v)
  local f = try("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped)
  if not f then return end
  -- the game counts either in degrees or in radians: the way he faces now tells which
  local now, real = n("ENTITY::GET_ENTITY_HEADING", ped), atan2(-f.x, f.y)
  local function wrap(a) return (a + math.pi) % (2 * math.pi) - math.pi end
  local rad, deg = math.abs(wrap(now - real)), math.abs(wrap(math.rad(now) - real))
  local unit = fly.unit or (rad <= deg and 1 or 180 / math.pi)
  if math.abs(rad - deg) > 0.05 then fly.unit = unit end     -- facing north both look right: not settled yet
  local h = real + math.max(-0.12, math.min(0.12, wrap(atan2(-v.x, v.y) - real)))
  if h < 0 then h = h + 2 * math.pi end
  try("ENTITY::SET_ENTITY_HEADING", ped, h * unit)
end
local function soar(ped, dt)
  local f, now, i = fly, vh.ticks(), input()
  if ped ~= f.ped or not able(ped) then return stop("ended") end
  for _, k in ipairs(HOLD) do try("PAD::DISABLE_CONTROL_ACTION", 0, k, true) end
  pcall(vh.block_input, "pad")                               -- up and down are not for the game now
  if not i.up then f.held = false end                        -- the press that took off is not yet a climb
  -- Two short taps of down: he lets go and falls. Holding it still only takes him down.
  if i.down and not f.sinks then
    if f.dip and now - f.dip < 400 then return stop("let go") end
    f.dip = now
  elseif not i.down and f.sinks and f.dip and now - f.dip > 250 then f.dip = nil end
  f.sinks = i.down
  local cam = try("CAM::GET_GAMEPLAY_CAM_ROT", 2) or {x = 0, y = 0, z = 0}
  local cx, sx, cz, sz = math.cos(cam.x), math.sin(cam.x), math.cos(cam.z), math.sin(cam.z)
  local w = {x = -sz * cx * i.y + cz * i.x, y = cz * cx * i.y + sz * i.x, z = sx * i.y}
  local l = math.sqrt(w.x ^ 2 + w.y ^ 2 + w.z ^ 2)
  if i.boost and l < 0.1 then w, l = {x = -sz * cx, y = cz * cx, z = sx}, 1 end
  if not f.sees then i.boost = false end                      -- blind, a boost could end inside a building
  -- Two taps of boost, the second one held.
  if i.boost and not f.boosting then
    f.super = f.tap ~= nil and now - f.tap < 400
    f.tap = now
  end
  f.boosting = i.boost
  if not i.boost then f.super, f.broke = false, false end
  local speed = f.super and SOUND or i.boost and BOOST or CRUISE * math.min(1, l)
  local want = l > 0.1 and {x = w.x / l * speed, y = w.y / l * speed, z = w.z / l * speed} or {x = 0, y = 0, z = 0}
  if i.up and not f.held then want.z = want.z + RISE end
  if i.down then want.z = want.z - RISE end
  -- Slower the nearer the ground, and down on it only when asked to.
  local real = n("ENTITY::GET_ENTITY_COORDS", ped, true)
  local pace = math.sqrt(f.v.x ^ 2 + f.v.y ^ 2 + f.v.z ^ 2)
  carried(f, real, dt, pace)
  f.turns, f.slow = f.turns + 1, math.max(f.slow, dt)
  -- Carried, he is where the game has him. Hanging still he keeps his spot. Moved far by something else, he goes on from there.
  if (not f.placed and pace > 0.3) or math.abs(real.x - f.p.x) + math.abs(real.y - f.p.y) + math.abs(real.z - f.p.z) > 6 + pace * 0.3 then
    f.p = {x = real.x, y = real.y, z = real.z}
  end
  local p = f.p
  local step = f.placed and dt or math.max(dt, 0.1)           -- carried, the next turn may be a while: look that far ahead
  local down = ray(ped, p, {x = p.x, y = p.y, z = p.z - 30})
  local floor = down and p.z - down
  local high = down or try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", ped, false) or 99
  if want.z < 0 then want.z = math.max(want.z, -math.max(i.down and 1.5 or 0, (high - 2) * 2)) end
  local k = math.min(1, dt * (f.super and 1.6 or i.boost and 2.5 or pace > BOOST + 5 and 2 or 4))
  for _, a in ipairs({"x", "y", "z"}) do f.v[a] = f.v[a] + (want[a] - f.v[a]) * k end
  if high < 6 and f.v.z < 0 then f.v.z = math.max(f.v.z, -math.max(1.5, (high - 1) * 3)) end
  -- Far faster than he can be stopped at a wall: it slows down for what is a second away, and where the city is not loaded yet.
  local s = math.sqrt(f.v.x ^ 2 + f.v.y ^ 2 + f.v.z ^ 2)
  if s > BOOST + 5 then
    local far = ray(ped, p, {x = p.x + f.v.x * 1.1, y = p.y + f.v.y * 1.1, z = p.z + f.v.z * 1.1})
    local loaded = try("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped)
    if loaded then f.loaded = true end
    local most = far and math.max(BOOST, far * 0.9) or SOUND
    -- For a moment it is always missing at this speed. Only when it stays so, and only down where there is something to hit.
    if loaded == false and f.loaded then f.gaps, f.miss = (f.gaps or 0) + 1, f.miss or now else f.miss = nil end
    if f.miss and now - f.miss > 500 and high < 60 then most = math.min(most, 140) end
    if s > most then f.v = {x = f.v.x / s * most, y = f.v.y / s * most, z = f.v.z / s * most} s = most end
  end
  if f.super and not f.fast and s > SOUND * 0.92 then
    f.fast = true
    if not f.broke then                                      -- once until boost is let go: a bend takes him below it and back
      f.broke, f.boom = true, now
      pcall(vh.audio.play, "boom.wav", {volume = 1})
      shake(1.0)
      vh.log(string.format("flight: SOUND BARRIER, %.0f m/s, height %.0f", s, high))
    end
  elseif f.fast and s < SOUND * 0.6 then f.fast = false end
  if s > BOOST + 20 then
    if now >= (f.load or 0) then f.load = now + 200 ahead(f, true) end
  elseif f.focus then ahead(f, false) end
  -- The way ahead: what is in it takes away the speed towards it, and he slides along.
  for _ = 1, 2 do
    local s = math.sqrt(f.v.x ^ 2 + f.v.y ^ 2 + f.v.z ^ 2)
    if s < 0.05 then break end
    local reach = s * step + 1.1
    local d, a = ray(ped, p, {x = p.x + f.v.x / s * reach, y = p.y + f.v.y / s * reach, z = p.z + f.v.z / s * reach})
    if not d then break end
    local into = f.v.x * a.x + f.v.y * a.y + f.v.z * a.z
    f.bumps = f.bumps + 1
    f.walls[(f.bumps % 2) + 1] = a
    if into >= 0 or a.x ^ 2 + a.y ^ 2 + a.z ^ 2 < 0.5 then f.v = {x = 0, y = 0, z = 0} break end
    f.v = {x = f.v.x - a.x * into, y = f.v.y - a.y * into, z = f.v.z - a.z * into}
    if _ == 2 then f.v = {x = 0, y = 0, z = 0} end           -- a corner
  end
  -- Sliding along at a slant he would creep into it: kept an arm's length off.
  for i = 1, 2 do
    local a = f.walls[i]
    local d = a and ray(ped, p, {x = p.x - a.x * 1.3, y = p.y - a.y * 1.3, z = p.z - a.z * 1.3})
    if a and not d then f.walls[i] = nil
    elseif a then
      local into, off = f.v.x * a.x + f.v.y * a.y + f.v.z * a.z, math.min(math.max(1.0 - d, 0), 0.3)
      if into < 0 then f.v = {x = f.v.x - a.x * into, y = f.v.y - a.y * into, z = f.v.z - a.z * into} end
      p.x, p.y, p.z = p.x + a.x * off, p.y + a.y * off, p.z + a.z * off
    end
  end
  if f.placed then
    p.x, p.y, p.z = p.x + f.v.x * dt, p.y + f.v.y * dt, p.z + f.v.z * dt
    if floor and p.z < floor + 1.0 then p.z = floor + 1.0 end
    try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = p.x, y = p.y, z = p.z}, false, false, false, 0.0)
    f.sent = 0
  else                                                       -- his speed, and a pull back to where he should be
    local c = {x = f.v.x + (p.x - real.x) * 5, y = f.v.y + (p.y - real.y) * 5, z = f.v.z + (p.z - real.z) * 5}
    if floor and real.z + c.z * 0.1 < floor + 1.0 then c.z = (floor + 1.0 - real.z) * 10 end
    try("ENTITY::SET_ENTITY_VELOCITY", ped, c)
    f.sent = math.sqrt(c.x ^ 2 + c.y ^ 2 + c.z ^ 2)
  end
  f.from, f.frombumps = {x = real.x, y = real.y, z = real.z}, f.bumps
  pcall(rings, f, now)
  local flat, all = math.sqrt(f.v.x ^ 2 + f.v.y ^ 2), math.sqrt(f.v.x ^ 2 + f.v.y ^ 2 + f.v.z ^ 2)
  f.top = math.max(f.top, all)
  if flat > 1.5 then face(ped, f.v) end
  local tilt = all > 0 and f.v.z / all or 0
  pose(f, (flat < 4 and "fly_hover") or (tilt > 0.5 and "fly_climb") or (tilt < -0.5 and "fly_dive") or (i.boost and "fly_boost") or "fly_cruise", now)
  if now >= f.look then
    vh.log(string.format("flight: %s, wants %.0f m/s, %.0f m from take-off, z %.0f, height %.1f, off by %.2f, bumps %d, gaps %d", f.clip, all,
      math.sqrt((real.x - f.at.x) ^ 2 + (real.y - f.at.y) ^ 2), real.z, high, math.sqrt((real.x - p.x) ^ 2 + (real.y - p.y) ^ 2 + (real.z - p.z) ^ 2), f.bumps, f.gaps or 0))
    local span = (now - f.since2) / 1000
    if span > 0.5 then vh.log(string.format("flight: %.0f turns a second, longest gap %.0f ms, %s", f.turns / span, f.slow * 1000, f.placed and "placed" or "carried")) end
    f.turns, f.slow, f.since2 = 0, 0, now
    f.look = now + 2000
  end
  f.down = i.down and high < 1.35 and f.down + dt or 0
  if f.down > 0.15 and now - f.start > 700 then stop("landed") end
end
local before, pulled, tapped, gliding
vh.on("glide:here", function() gliding = vh.ticks() end)
vh.on_frame(function()
  local now = vh.ticks() / 1000
  local dt = before and now - before or 0
  before = now
  if dt <= 0 or dt > 0.5 then return end
  local ped = me()
  if fly then vh.emit("flight:busy", true) return soar(ped, dt) end
  local jump = (vh.pad() or {}).a or key("SPACE") or false
  local new = jump and not was
  was = jump
  local up = try("ENTITY::IS_ENTITY_IN_AIR", ped)
  air = up and air + dt or 0
  if pulled and vh.ticks() - pulled > 600 then pulled = nil end
  if new then                                                -- why a take-off did or did not happen
    local t = vh.ticks()
    if up or (tapped and t - tapped < 700) then vh.log(string.format("flight: jump pressed, in the air %s for %.2f s, grapnel %s, able %s", tostring(up), air, tostring(pulled ~= nil), tostring(able(ped)))) end
    tapped = t
  end
  if gliding and vh.ticks() - gliding < 1000 then return end   -- the glide has the jump button; a second press in it comes here
  if new and not pulled and air > 0.08 and able(ped) then start(ped) end
end)
vh.on("cloud-moves:warp", function() if fly then stop("warp") end end)
vh.on("grapple:on", function(v)                              -- the grapnel has him: flying ends, and no take-off meanwhile
  pulled = v and vh.ticks() or nil
  if pulled and fly then stop("warp") end
end)
vh.on("grapple:still", function() pulled = vh.ticks() end)     -- the grapnel says so while it lasts: a lost word cannot ground him for good
vh.on("flight:go", function()                                -- a warp that ends in the open air
  local ped = me()
  if aside or fly or not able(ped) then return end
  start(ped)
  if fly then fly.v.z = 0 vh.emit("flight:on", true) end
end)
vh.on("mission_started", function() mission = true end)
vh.on("mission_ended", function() mission = false end)
vh.on_unload(function() if fly then stop("mod closed") end end)
vh.log("flight: ready, jump and press jump again in the air")
vh.every(3000, function() vh.emit("flight:here", true) end)
