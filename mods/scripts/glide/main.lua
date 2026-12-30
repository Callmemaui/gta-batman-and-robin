-- Glide (Batman's cape glide, the game's own body motions): in the air, press jump and he spreads out and glides.
-- Pad: left stick turns, push it forward to dive, pull it back to swoop up and trade speed for height. B folds the cape,
-- A again takes off into flight. Keys: space, W dive, S up, A and D turn, X folds. The grapnel works out of a glide.
-- He rides on an unseen object that the game carries every frame (measured: all of its speed), so it is smooth.
local n = vh.native
local function try(name, ...) local ok, r = pcall(n, name, ...) if ok then return r end end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local atan2 = math.atan2 or math.atan
local function slot(size)                                 -- 16 byte aligned room for the game to write into (as in flight)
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
local PROBE_RESULT = 0xAEF704E212175383
local hit, where, normal, what = slot(), slot(), slot(), slot()
local function vec(x, y, z) return {x = x, y = y, z = z} end
local function add(a, b, k) k = k or 1 return vec(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k) end
local function sub(a, b) return vec(a.x - b.x, a.y - b.y, a.z - b.z) end
local function dot(a, b) return a.x * b.x + a.y * b.y + a.z * b.z end
local function len(a) return math.sqrt(dot(a, a)) end
local function unit(a) local l = len(a) return l > 1e-6 and vec(a.x / l, a.y / l, a.z / l) or vec(0, 0, 0) end
-- The first wall, ground or object between two points: where, and which way it faces.
local function ray(ped, a, b)
  hit.buf:set_i32(hit.off, 0)
  local id = try("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", a, b, 1 + 16, ped, 7)
  if not id or id == 0 or try(PROBE_RESULT, id, hit.arg, where.arg, normal.arg, what.arg, false) ~= 2 or hit.buf:i32(hit.off) == 0 then return nil end
  return vec(where.buf:f32(where.off), where.buf:f32(where.off + 4), where.buf:f32(where.off + 8)),
    vec(normal.buf:f32(normal.off), normal.buf:f32(normal.off + 4), normal.buf:f32(normal.off + 8))
end
local function code(e)                                     -- the handle as the emotes plugin wants it
  local a, b = tostring(e):match("(%x+):(%x+)")
  if not a or #a ~= 16 or #b ~= 16 then return nil end
  local function turn(s) return (s:gsub("(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)(%x%x)", "%8%7%6%5%4%3%2%1"):lower()) end
  return turn(a) .. turn(b)
end
local function key(name) local ok, d = pcall(vh.key_down, name) return ok and d or false end
local mission = false
local function able(ped)
  return not (mission or try("ENTITY::IS_ENTITY_DEAD", ped) or try("PED::IS_PED_IN_ANY_VEHICLE", ped, true, false, false) or try("PED::IS_PED_RAGDOLL", ped)
    or try("PED::IS_PED_SWIMMING", ped) or try("PED::IS_PED_CLIMBING", ped))
end
local HOLD = {"INPUT_ATTACK", "INPUT_ATTACK2", "INPUT_MELEE_ATTACK", "INPUT_MELEE_ATTACK_LIGHT", "INPUT_MELEE_ATTACK_HEAVY", "INPUT_JUMP", "INPUT_COVER"}
for i, k in ipairs(HOLD) do HOLD[i] = vh.joaat(k) end
local GLIDE, DIVE, UP = -0.14, -1.45, 0.45                    -- how the path tips, in radians: a full dive is nearly straight down
local CRUISE, TOP, STALL = 34, 95, 16                         -- metres a second
-- Speed: a dive builds it, the steeper the faster; flying level keeps it, and it bleeds off slowly; climbing spends it.
local function faster(s, tip, dt)
  if tip < GLIDE then
    local down = (math.sin(-tip) - math.sin(-GLIDE)) / (math.sin(-DIVE) - math.sin(-GLIDE))
    s = s + down * 32 * dt
  elseif tip > 0 then s = s - 9.8 * math.sin(tip) * dt end
  if s > CRUISE then s = math.max(CRUISE, s - (s - CRUISE) * 0.07 * dt - 0.3 * dt)
  else s = math.min(CRUISE, s + 8 * dt * (tip <= 0 and 1 or 0)) end
  return math.max(6, math.min(TOP, s))
end
local said = false
local TURN = 1.1                                              -- radians a second
local cart, fly, landing, was, air, grap, flying, rest = nil, nil, nil, true, 0, -9, -9, 0
local function park()
  if not cart or not try("ENTITY::DOES_ENTITY_EXIST", cart) then return end
  try("ENTITY::SET_ENTITY_VELOCITY", cart, vec(0, 0, 0))
  local q = try("ENTITY::GET_ENTITY_COORDS", cart, true)
  if q then try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", cart, add(q, vec(0, 0, -200)), false, false, false, 0.0) end
  try("ENTITY::FREEZE_ENTITY_POSITION", cart, true)
end
local function turn_to(e, psi)                                -- heading in radians; the game counts in one of two units
  local f, now = try("ENTITY::GET_ENTITY_FORWARD_VECTOR", e), try("ENTITY::GET_ENTITY_HEADING", e)
  if not f or not now or not fly then return end
  local real = atan2(-f.x, f.y)
  local function wrap(a) return (a + math.pi) % (2 * math.pi) - math.pi end
  local rad, deg = math.abs(wrap(now - real)), math.abs(wrap(math.rad(now) - real))
  if math.abs(rad - deg) > 0.05 then fly.unit = rad < deg and 1 or 180 / math.pi end
  local h = psi % (2 * math.pi)
  try("ENTITY::SET_ENTITY_HEADING", e, h * (fly.unit or 1))
end
local function ride(ped, at, psi)                             -- true when he is on it
  if not cart or not try("ENTITY::DOES_ENTITY_EXIST", cart) then
    local ok, o = pcall(function() return vh.spawn_object(vh.find_model("prop_am_roadcone_light_01a"), at) end)
    if not ok or not o then vh.log("glide: no carrier: " .. tostring(o)) cart = nil return false end
    cart = o
    try("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", cart, true, true)
  end
  try("ENTITY::SET_ENTITY_VISIBLE", cart, false)
  try("ENTITY::SET_ENTITY_ALPHA", cart, 0, false)
  try("ENTITY::SET_ENTITY_COLLISION", cart, false, false, false)
  try("ENTITY::FREEZE_ENTITY_POSITION", cart, false)
  try("ENTITY::SET_ENTITY_HAS_GRAVITY", cart, false)
  try("ENTITY::SET_ENTITY_MAX_SPEED", cart, 200.0)
  try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", cart, at, false, false, false, 0.0)
  turn_to(cart, psi)
  try("ENTITY::ATTACH_ENTITY_TO_ENTITY", ped, cart, 0, vec(0, 0, 0), vec(0, 0, 0), false, false, false, false, 2)
  if try("ENTITY::IS_ENTITY_ATTACHED", ped) then return true end
  vh.log("glide: could not put him on the carrier")
  park()
  return false
end
local function hold_body(ped, held)
  try("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
  try("ENTITY::SET_ENTITY_HAS_GRAVITY", ped, not held)
  try("PED::SET_PED_CAN_RAGDOLL", ped, not held)
end
-- What the game says he is doing, for the log. A long fall turns him limp: that must not stop the cape opening.
local function state(ped)
  local out = {}
  for _, q in ipairs({{"dead", "ENTITY::IS_ENTITY_DEAD"}, {"limp", "PED::IS_PED_RAGDOLL"}, {"swimming", "PED::IS_PED_SWIMMING"},
      {"climbing", "PED::IS_PED_CLIMBING"}, {"falling", "PED::IS_PED_FALLING"}, {"attached", "ENTITY::IS_ENTITY_ATTACHED"}}) do
    if try(q[2], ped) then out[#out + 1] = q[1] end
  end
  if try("PED::IS_PED_IN_ANY_VEHICLE", ped, true, false, false) then out[#out + 1] = "in a vehicle" end
  if mission then out[#out + 1] = "mission" end
  return table.concat(out, " ")
end
local function can(ped)                                       -- limp or climbing is fine here
  return not (mission or try("ENTITY::IS_ENTITY_DEAD", ped) or try("PED::IS_PED_IN_ANY_VEHICLE", ped, true, false, false) or try("PED::IS_PED_SWIMMING", ped))
end
local function steady(ped)                                    -- out of the limp fall, and no falling back into it
  try("PED::SET_PED_CAN_RAGDOLL", ped, false)
  if try("PED::IS_PED_RAGDOLL", ped) or try("PED::IS_PED_FALLING", ped) then
    local ok, err = pcall(n, "TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, false, false)
    if not ok then vh.log("glide: could not end the fall: " .. tostring(err)) end
  end
end
-- Poses: loop, dive, up, left, right. Each change has its own clip that slides from the one into the other.
local function show(f, pose, now)
  if f.pose == pose or (f.since and now - f.since < 450) then return end
  local clip = "glide_" .. f.pose .. "_" .. pose
  f.pose, f.since = pose, now
  vh.emit("vi_emotes:pose", {cmd = "play", clip = clip, ped = f.code})
end
-- The whole body tips with the path: head down in a dive, a little head up as he swoops. The carrier turns, he with it.
local function aim(f, dt)
  local want = 0
  if f.tip < GLIDE then want = math.max(-1.5, (f.tip - GLIDE) * 1.15) elseif f.tip > 0 then want = f.tip * 0.8 end
  f.lean = f.lean + (want - f.lean) * math.min(1, dt * 6)
  turn_to(cart, f.psi)                                        -- also finds out which unit the game turns in
  local u = f.unit or 1
  try("ENTITY::SET_ENTITY_ROTATION", cart, vec(f.lean * u, 0, (f.psi % (2 * math.pi)) * u), 2, true)
  if f.lean < -0.8 and not f.told then                        -- for the log: did his body follow?
    local fw = try("ENTITY::GET_ENTITY_FORWARD_VECTOR", f.ped)
    if fw then f.told = true vh.log(string.format("glide: diving, tipped %.0f degrees, his body %.0f", math.deg(f.lean), math.deg(math.asin(math.max(-1, math.min(1, fw.z)))))) end
  end
end
-- Sounds: the game's own, played where he is and moved along each tick, or he would leave them behind.
-- play_at(file, position, range, {volume, loop}); move(id, position); volume(id, level).
local RANGE = 60
local voices = {}                                             -- name -> id
local function hush(name) if voices[name] then pcall(vh.audio.stop, voices[name]) voices[name] = nil end end
local function quiet() for k in pairs(voices) do hush(k) end end
local function voice(name, file, p, loud, looped)
  local ok, id = pcall(vh.audio.play_at, file, p, RANGE, {volume = loud, loop = looped or nil})
  if ok and id then voices[name] = id end
  if not said then said = true vh.log("glide: sound " .. file .. " -> " .. tostring(id)) end
end
local function loop(name, file, p, loud)
  if not voices[name] then voice(name, file, p, loud, true)
  else pcall(vh.audio.volume, voices[name], loud) end
end
local function sounds(f, p)
  if not vh.audio or not vh.audio.play_at then return end
  loop("wind", "wind.wav", p, 0.3 + 0.6 * math.max(0, math.min(1, (f.s - 15) / 50)))
  if not f.launch then
    if f.tip < -0.5 then
      if not f.diving then f.diving = true voice("snap", "snap.wav", p, 0.8) end
      loop("dive", "dive.wav", p, 0.3 + 0.7 * math.max(0, math.min(1, (-f.tip - 0.5) / 0.9)))
    elseif f.tip > -0.35 and f.diving then f.diving = false hush("dive") end
  end
  for _, id in pairs(voices) do pcall(vh.audio.move, id, p) end
end
local function stop(why)
  quiet()
  local f = fly
  if not f then return end
  local p = try("ENTITY::GET_ENTITY_COORDS", f.ped, true)
  fly, rest = nil, 0.3
  try("ENTITY::DETACH_ENTITY", f.ped, false, false)
  park()
  if try("ENTITY::DOES_ENTITY_EXIST", f.ped) then
    hold_body(f.ped, false)
    try("ENTITY::SET_ENTITY_ROTATION", f.ped, vec(0, 0, (f.psi % (2 * math.pi)) * (f.unit or 1)), 2, true)   -- upright again
    local d = vec(-math.sin(f.psi), math.cos(f.psi), 0)
    if why == "landed" and p then
      if f.floor then try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", f.ped, vec(p.x, p.y, f.floor + 1.0), false, false, false, 0.0) end
      try("ENTITY::SET_ENTITY_VELOCITY", f.ped, vec(d.x * 4, d.y * 4, -0.5))
      try("TASK::CLEAR_PED_TASKS", f.ped, false, false)
    elseif why == "wall" then try("ENTITY::SET_ENTITY_VELOCITY", f.ped, vec(-d.x * 2, -d.y * 2, -1))
    elseif why ~= "grapnel" then
      local k = math.min(1, 18 / math.max(1, f.s))
      try("ENTITY::SET_ENTITY_VELOCITY", f.ped, vec(d.x * f.s * k, d.y * f.s * k, -3))
    end
  end
  if why == "landed" then
    vh.emit("vi_emotes:pose", {cmd = "play", clip = "glide_land", ped = f.code})
    landing = {t = 0.7, code = f.code}
  elseif why ~= "grapnel" then vh.emit("vi_emotes:pose", {cmd = "stop", ped = f.code}) end
  vh.log(string.format("glide: %s after %.1f s, fastest %.0f m/s, carrier gave %.0f%% of the speed", why, f.t, f.top, f.asked > 0 and f.got / f.asked * 100 or 0))
end
local function start(ped, speed, tip, launch)
  local c, p = code(ped), try("ENTITY::GET_ENTITY_COORDS", ped, true)
  local fw = try("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped)
  if not c or not p or not fw then return end
  fly = {ped = ped, code = c, t = 0, pose = "loop", lean = 0, s = speed, tip = tip, psi = atan2(-fw.x, fw.y), top = 0, asked = 0, got = 0, sent = 0}
  landing = nil
  local was_doing = state(ped)
  steady(ped)
  hold_body(ped, true)
  if not ride(ped, p, fly.psi) then hold_body(ped, false) fly = nil return end
  vh.emit("vi_emotes:pose", {cmd = "play", clip = launch and "grap_launch" or "glide_open", ped = c})
  fly.since = vh.ticks() + 250
  if launch then fly.launch, fly.from = true, p.z
  else said = false voice("open", "open.wav", p, 0.9) end
  vh.log(string.format("glide: opened, %.0f m/s (%s)", speed, was_doing))
end
local LAUNCH = 0.9                                            -- seconds going up before the cape opens
local function rise(f, p, dt)
  local u = f.t / LAUNCH
  local up, on = 25 * (1 - 0.72 * u), f.t < 0.3 and 2 or 30   -- clear of the edge first, then forward over it
  local v = vec(-math.sin(f.psi) * on, math.cos(f.psi) * on, up)
  if f.t > 0.45 then
    local hit = ray(f.ped, p, add(p, unit(v), len(v) * 0.1 + 1.0))
    if hit then v = vec(0, 0, up) end                          -- something in the way: up and over it
  end
  turn_to(cart, f.psi)
  try("ENTITY::SET_ENTITY_VELOCITY", cart, v)
  f.sent = len(v)
  if u >= 1 then                                               -- at the top: the cape opens
    f.launch, f.s, f.tip = nil, 34, 0.2
    vh.emit("vi_emotes:pose", {cmd = "play", clip = "glide_open", ped = f.code})
    voice("open", "open.wav", p, 0.9)
    f.t, f.since = 0, vh.ticks() + 250
    vh.log(string.format("glide: open at the top of the launch, %.0f m up", p.z - f.from))
  end
end
local function input()
  local p = vh.pad() or {}
  local function dead(v) v = v or 0 return math.abs(v) > 0.18 and v or 0 end
  local x, y = dead(p.lx), dead(p.ly)
  if x == 0 and y == 0 then x, y = (key("D") and 1 or 0) - (key("A") and 1 or 0), (key("W") and 1 or 0) - (key("S") and 1 or 0) end
  return {x = x, y = y, jump = p.a or key("SPACE") or false, fold = p.b or key("X") or false}
end
local function soar(dt, i, new)
  local f = fly
  f.t = f.t + dt
  if f.ped ~= me() or not can(f.ped) then vh.log("glide: stopped by: " .. (f.ped ~= me() and "another character " or "") .. state(f.ped)) return stop("ended") end
  if not try("ENTITY::IS_ENTITY_ATTACHED", f.ped) then       -- knocked off the carrier: put back, a few times at most
    f.slips = (f.slips or 0) + 1
    vh.log("glide: came off the carrier: " .. state(f.ped))
    local at = try("ENTITY::GET_ENTITY_COORDS", f.ped, true)
    steady(f.ped)
    if f.slips > 3 or not at or not ride(f.ped, at, f.psi) then return stop("ended") end
    f.last = nil
  end
  for _, k in ipairs(HOLD) do try("PAD::DISABLE_CONTROL_ACTION", 0, k, true) end
  if i.fold then return stop("folded") end
  if new and f.t > 0.4 then                                   -- jump again: into flight
    stop("took off")
    vh.emit("flight:go", true)
    return
  end
  local p = try("ENTITY::GET_ENTITY_COORDS", cart, true)
  if not p then return stop("ended") end
  if f.last and f.sent > 0 and dt < 0.5 then f.asked, f.got = f.asked + f.sent * dt, f.got + len(sub(p, f.last)) end
  f.last = p
  sounds(f, p)
  if f.launch then return rise(f, p, dt) end
  -- where the path should tip, and what that does to the speed
  local want = GLIDE
  if i.y > 0 then want = GLIDE + (DIVE - GLIDE) * i.y elseif i.y < 0 then want = GLIDE + (UP - GLIDE) * -i.y end
  if f.s < STALL then want = math.min(want, -0.45) end        -- too slow to hold him: the nose drops
  local k = math.min(1, dt * 2.6)
  f.tip = f.tip + (want - f.tip) * k
  f.s = faster(f.s, f.tip, dt)
  f.psi = f.psi - i.x * TURN * dt
  local flat = f.s * math.cos(f.tip)
  local v = vec(-math.sin(f.psi) * flat, math.cos(f.psi) * flat, f.s * math.sin(f.tip))
  f.top = math.max(f.top, f.s)
  -- the ground and what is ahead
  local under = ray(f.ped, p, vec(p.x, p.y, p.z - math.max(2.0, -v.z * 0.15 + 1.4)))
  if under and v.z <= 0.5 and f.t > 0.25 then f.floor = under.z return stop("landed") end
  local speed = len(v)
  local hit, face = ray(f.ped, p, add(p, unit(v), speed * 0.12 + 1.0))
  if hit then
    if face.z > 0.7 then f.floor = hit.z return stop("landed") end
    return stop("wall")
  end
  aim(f, dt)
  try("ENTITY::SET_ENTITY_VELOCITY", cart, v)
  f.sent = speed
  local now = vh.ticks()
  if f.t > 0.5 then
    local side = (f.pose == "left" or f.pose == "right") and 0.3 or 0.5     -- some give, so it does not flicker between two
    show(f, (i.x < -side and "left") or (i.x > side and "right") or (f.tip < (f.pose == "dive" and -0.35 or -0.5) and "dive")
      or (f.tip > (f.pose == "up" and 0.02 or 0.12) and "up") or "loop", now)
  end
end
-- Only Batman and Robin have this gear. A skin is told by its model number (Custom Characters\loader\list.txt):
-- a new Batman or Robin build gets a new number, to be added here.
local SKINS = {
  ["740bf32e"] = true,   -- Batman (Arkham Knight fixed)
  ["44e06f32"] = true,   -- Batman (Arkham Knight HD cape 2)
  ["2a755813"] = true,   -- Batman (Arkham Knight HD cape 3)
  ["3fea97d6"] = true,   -- Batman (Arkham Knight smooth cape)
  ["ef4e763f"] = true,   -- Batman (Arkham Knight HD cape)
  ["6a6530da"] = true,   -- Batman (Arkham Knight sharper)
  ["f749e02e"] = true,   -- Batman (Arkham Knight)
  ["ee778ec9"] = true,   -- Robin (Arkham Knight fixed)
  ["4a0bdcbb"] = true,   -- Robin (Arkham Knight)
}
local worn, known
local function wearing(ped)
  local m = try("ENTITY::GET_ENTITY_MODEL", ped)
  if m ~= worn then
    worn = m
    local s = math.type and math.type(m) == "integer" and string.format("%016x", m) or string.lower(tostring(m)):gsub("^0x", "")
    known = SKINS[(string.rep("0", 8) .. s):sub(-8)] or false   -- the game gives the last half of the number
    vh.log("glide: skin " .. s .. (known and " (Batman or Robin)" or " (not Batman or Robin: off)"))
  end
  return known
end
local before
vh.on_frame(function()
  local now = vh.ticks() / 1000
  local dt = before and now - before or 0
  before = now
  local ours = fly ~= nil or wearing(me())
  if ours then vh.emit("glide:here", true) end               -- flight leaves the jump button to us, the grapnel throws into a glide
  if dt <= 0 or dt > 0.5 then return end
  rest = math.max(0, rest - dt)
  local i = input()
  local new = i.jump and not was
  was = i.jump
  if fly then return soar(dt, i, new) end
  if not ours and not landing then return end
  if landing then
    landing.t = landing.t - dt
    if landing.t <= 0 then vh.emit("vi_emotes:pose", {cmd = "stop", ped = landing.code}) landing = nil end
  end
  local ped = me()
  if not ours then return end
  air = try("ENTITY::IS_ENTITY_IN_AIR", ped) and air + dt or 0
  if not new or air < 0.12 or rest > 0 or now - grap < 0.6 or now - flying < 0.6 then return end
  if not can(ped) then vh.log("glide: not opened: " .. state(ped)) return end
  local p = try("ENTITY::GET_ENTITY_COORDS", ped, true)
  if not p then return end
  if ray(ped, p, vec(p.x, p.y, p.z - 3.5)) then return end    -- too low: an ordinary jump
  start(ped, 28, -0.3)
end)
vh.on("glide:go", function()                                  -- the grapnel's boost throws him into a glide
  local ped = me()
  if fly or not can(ped) then return end
  grap = 0
  start(ped, 34, 0.2, true)
end)
vh.on("grapple:on", function(v) if v then stop("grapnel") end end)
vh.on("grapple:still", function() grap = vh.ticks() / 1000 end)
vh.on("flight:busy", function() flying = vh.ticks() / 1000 end)
vh.on("cloud-moves:warp", function() stop("ended") end)
vh.on("mission_started", function() mission = true end)
vh.on("mission_ended", function() mission = false end)
vh.on_unload(function() stop("ended") end)
vh.log("glide: ready, press jump in the air")
