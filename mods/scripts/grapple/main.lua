-- Grapnel: a mark shows the ledge or roof you are looking at. Press, the line shoots out and pulls you up onto it.
-- Pad: RB fires, B or RB again lets go, hold A on the way for a boost that throws you high over the edge into flight.
-- Keys: Z fires and lets go, space boosts, 0 turns the whole thing off and on. Nothing while aiming (LT / right mouse).
local n = vh.native
local function try(name, ...) local ok, r = pcall(n, name, ...) if ok then return r end end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local NEAR, FAR, SPEED, BOOSTED = 5, 90, 32, 45          -- metres, metres a second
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
local hit, where, normal, what, sx, sy = slot(), slot(), slot(), slot(), slot(8), slot(8)
local function vec(x, y, z) return {x = x, y = y, z = z} end
local function add(a, b, k) k = k or 1 return vec(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k) end
local function sub(a, b) return vec(a.x - b.x, a.y - b.y, a.z - b.z) end
local function dot(a, b) return a.x * b.x + a.y * b.y + a.z * b.z end
local function len(a) return math.sqrt(dot(a, a)) end
local function unit(a) local l = len(a) return l > 1e-6 and vec(a.x / l, a.y / l, a.z / l) or vec(0, 0, 0) end
-- The first wall, ground or object between two points: where, and which way it faces.
local function ray(ped, a, b, flags)
  hit.buf:set_i32(hit.off, 0)
  what.buf:set_i64(what.off, 0) what.buf:set_i64(what.off + 8, 0)
  local id = try("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", a, b, flags or 1 + 16, ped, 7)
  if not id or id == 0 or try(PROBE_RESULT, id, hit.arg, where.arg, normal.arg, what.arg, false) ~= 2 or hit.buf:i32(hit.off) == 0 then return nil end
  return vec(where.buf:f32(where.off), where.buf:f32(where.off + 4), where.buf:f32(where.off + 8)),
    vec(normal.buf:f32(normal.off), normal.buf:f32(normal.off + 4), normal.buf:f32(normal.off + 8))
end
local function screen(p)
  if not try("GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD", p, sx.arg, sy.arg) then return nil end
  local x, y = sx.buf:f32(sx.off), sy.buf:f32(sy.off)
  if x ~= x or x < -1 or x > 2 or y ~= y or y < -1 or y > 2 then return nil end
  return x, y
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
-- Where the line would take him if he fired down this direction: an edge to get over, or a floor higher or well away.
local function ledge(ped, me_at, from, d)
  local h, face = ray(ped, from, add(from, d, FAR))
  if not h then return nil end
  local land, lip
  if face.z > 0.7 then                                     -- a floor or roof seen from above
    local flat = math.sqrt((h.x - me_at.x) ^ 2 + (h.y - me_at.y) ^ 2)
    if h.z - (me_at.z - 1) < 2.5 or flat < 2 then return nil end      -- never flat ground
    land = add(h, vec(0, 0, 1))
    lip = add(land, vec(0, 0, math.max(1.0, math.min(3, len(sub(land, me_at)) * 0.08))))
  elseif math.abs(face.z) < 0.5 then                       -- a wall: find its top edge
    local out = unit(vec(face.x, face.y, 0))
    local inside = add(h, out, -0.6)
    local top
    for _, up in ipairs({4, 12, 30}) do
      local t, tn = ray(ped, add(inside, vec(0, 0, up)), add(inside, vec(0, 0, -0.3)))
      if t and tn.z > 0.6 and t.z < h.z + up - 0.2 then top = t break end
    end
    if not top or top.z - (me_at.z - 1) < 2.5 then return nil end
    land = add(top, vec(0, 0, 1))
    lip = vec(h.x + out.x * 0.9, h.y + out.y * 0.9, top.z + 1.6)
  else return nil end
  local way = len(sub(lip, me_at))
  if way < NEAR or way > FAR then return nil end
  if ray(ped, add(me_at, vec(0, 0, 0.6)), lip) then return nil end      -- something is in the way
  if ray(ped, lip, land) then return nil end
  return {land = land, lip = lip, at = vec(land.x, land.y, land.z - 1), way = way}
end
-- ---- vehicles: a car or truck (or boat, bike) is landed on, a helicopter or plane is hung under --------------
local kinds = {}
local function kind_of(v)
  local ok, key = pcall(vh.model_key, v)
  if not ok or not key then return "car" end
  if kinds[key] == nil then
    kinds[key] = (try("VEHICLE::IS_THIS_MODEL_A_HELI", key) == true or try("VEHICLE::IS_THIS_MODEL_A_PLANE", key) == true) and "air" or "car"
  end
  return kinds[key]
end
local function there_is(v) return v ~= nil and try("ENTITY::DOES_ENTITY_EXIST", v) == true end
local function off(v, o) return try("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", v, o) end
local function speed_of(v) return try("ENTITY::GET_ENTITY_VELOCITY", v) or vec(0, 0, 0) end
-- Where on it he ends up, measured by probing its roof from above or its belly from below.
local function seat_on(ped, v, kind)
  local c = off(v, vec(0, 0, 0))
  if not c then return nil end
  local from, to = off(v, vec(0, 0, kind == "air" and -7 or 7)), c
  local h = ray(ped, from, to, 2)
  local z = h and (h.z - c.z) or (kind == "air" and -1.0 or 0.9)
  if kind == "air" then return vec(0, 0, z - 1.05), vec(0, 0, z), vec(0, 0, z - 2.6) end
  return vec(0, 0, z + 1.0), vec(0, 0, z), vec(0, 0, z + 2.6)
end
local function moving(g)                                   -- its points, where it is now
  local land, at, lip = off(g.veh, g.seat), off(g.veh, g.skin), off(g.veh, g.near)
  if land and at and lip then g.land, g.at, g.lip = land, at, lip return true end
  return false
end
local AROUND = {{0, 0}, {0, 0.02}, {0, -0.02}, {0.02, 0}, {-0.02, 0}, {0.045, 0}, {0, 0.05}, {0, -0.05}}
local function vehicle_aim(ped, p, c, r)
  for _, o in ipairs(AROUND) do
    local pitch, yaw = r.x + o[1], r.z + o[2]
    local d = vec(-math.sin(yaw) * math.cos(pitch), math.cos(yaw) * math.cos(pitch), math.sin(pitch))
    local from = add(c, d, math.max(0, dot(sub(p, c), d)) + 0.6)
    local h = ray(ped, from, add(from, d, FAR), 1 + 2 + 16)
    if h then
      local e = what.buf:entity(what.off)
      if e and there_is(e) and try("ENTITY::IS_ENTITY_A_VEHICLE", e) then
        local kind = kind_of(e)
        if kind == "air" and try("ENTITY::IS_ENTITY_IN_AIR", e) ~= true then kind = "car" end   -- one on the ground is landed on
        local seat, skin, near = seat_on(ped, e, kind)
        local g = seat and {veh = e, kind = kind, seat = seat, skin = skin, near = near}
        if g and moving(g) then
          g.way = len(sub(g.land, p))
          if g.way > 2.5 and g.way < FAR and not ray(ped, add(p, vec(0, 0, 0.6)), g.lip, 1) then return g end
        end
      end
    end
  end
end
local function aim(ped)
  local p, c, r = n("ENTITY::GET_ENTITY_COORDS", ped, true), try("CAM::GET_GAMEPLAY_CAM_COORD"), try("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  if not c or not r then return nil end
  local v = vehicle_aim(ped, p, c, r)
  if v then return v end
  for _, off in ipairs({0, 0.07, -0.06, 0.15, 0.24}) do    -- straight ahead first, then a little above and below
    local pitch = r.x + off
    local d = vec(-math.sin(r.z) * math.cos(pitch), math.cos(r.z) * math.cos(pitch), math.sin(pitch))
    local lead = math.max(0, dot(sub(p, c), d)) + 0.6
    local g = ledge(ped, p, add(c, d, lead), d)
    if g then return g end
  end
end
local function other_camera()                              -- the free camera or a cut scene: RB is not for him then
  local a, b = try("CAM::GET_FINAL_RENDERED_CAM_COORD"), try("CAM::GET_GAMEPLAY_CAM_COORD")
  return a ~= nil and b ~= nil and len(sub(a, b)) > 1.5
end
local function hand(ped)
  local p = n("ENTITY::GET_ENTITY_COORDS", ped, true)
  local h = try("PED::GET_PED_BONE_COORDS", ped, 57005, 0.0, 0.0, 0.0)
  if type(h) == "table" or type(h) == "userdata" then
    if h.x and len(sub(h, p)) < 2 then return h end
  end
  return add(p, vec(0, 0, 0.4))
end
local function stroke(x1, y1, x2, y2, wide, col) if x1 and x2 then vh.draw.line(x1, y1, x2, y2, wide, col) end end
-- The launcher in his fist, the braided line, and a three pronged hook on the end of it.
local function cable(a, b, part, slack)
  local tip = add(a, sub(b, a), part)
  local along = unit(sub(b, a))
  local nose = add(a, along, 0.22)
  local x0, y0 = screen(a)
  local xn, yn = screen(nose)
  local px, py = xn, yn
  for k = 1, 6 do                                            -- in six pieces, so it can whip while it flies out
    local u = k / 6
    local q = add(nose, sub(tip, nose), u)
    q.z = q.z - math.sin(u * math.pi) * slack
    local x, y = screen(q)
    stroke(px, py, x, y, 0.0042, 0x0B0D0FFF)
    stroke(px, py, x, y, 0.0013, 0x9AA4AEFF)
    px, py = x, y
  end
  stroke(x0, y0, xn, yn, 0.011, 0x15171AFF)
  stroke(x0, y0, xn, yn, 0.004, 0x565E66FF)
  local side = unit(vec(-along.y, along.x, 0))
  for _, d in ipairs({side, vec(-side.x, -side.y, 0), vec(0, 0, 1)}) do
    local x1, y1 = screen(tip)
    local x2, y2 = screen(add(add(tip, along, -0.28), d, 0.2))
    stroke(x1, y1, x2, y2, 0.0034, 0xC8D0D8FF)
  end
end
local function mark(g)
  local x, y = screen(g.at)
  if not x then return end
  local s, w = 0.014, 0.5625
  local col = 0xE8ECF0E0
  vh.draw.line(x - s * w, y, x, y - s, 0.002, col) vh.draw.line(x, y - s, x + s * w, y, 0.002, col)
  vh.draw.line(x + s * w, y, x, y + s, 0.002, col) vh.draw.line(x, y + s, x - s * w, y, 0.002, col)
end
local on, pull, was, shown, rest = true, nil, {}, nil, 0
local function sound(name, volume) local ok, id = pcall(vh.audio.play, name, {volume = volume}) return ok and id or nil end
local function pose(f, clip)
  if f.clip == clip then return end
  f.clip = clip
  vh.emit("vi_emotes:pose", {cmd = "play", clip = clip, ped = f.code})
end
local settle                                                -- the crouch on the ledge, held a moment after he arrives
local function hold_body(ped, held)
  try("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
  try("ENTITY::SET_ENTITY_HAS_GRAVITY", ped, not held)
  try("PED::SET_PED_CAN_RAGDOLL", ped, not held)
end
-- What moves smoothly is a loose object: the game carries it every frame (measured: 99% of its speed), while it cancels most of
-- a speed given to him. So he rides on an unseen lamp, and the lamp is given the speed.
local cart
local function park()
  if not cart or not try("ENTITY::DOES_ENTITY_EXIST", cart) then return end
  try("ENTITY::SET_ENTITY_VELOCITY", cart, vec(0, 0, 0))
  local q = try("ENTITY::GET_ENTITY_COORDS", cart, true)
  if q then try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", cart, add(q, vec(0, 0, -200)), false, false, false, 0.0) end
  try("ENTITY::FREEZE_ENTITY_POSITION", cart, true)
end
local function ride(ped, at)                                -- true when he is on it
  if not cart or not try("ENTITY::DOES_ENTITY_EXIST", cart) then
    local ok, o = pcall(function() return vh.spawn_object(vh.find_model("prop_am_roadcone_light_01a"), at) end)
    if not ok or not o then vh.log("grapple: no carrier: " .. tostring(o)) cart = nil return false end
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
  try("ENTITY::ATTACH_ENTITY_TO_ENTITY", ped, cart, 0, vec(0, 0, 0), vec(0, 0, try("ENTITY::GET_ENTITY_HEADING", ped) or 0),
    false, false, false, false, 2)
  if try("ENTITY::IS_ENTITY_ATTACHED", ped) then return true end
  vh.log("grapple: could not put him on the carrier")
  park()
  return false
end
local gliding                                              -- when the glide last said it is there
vh.on("glide:here", function() gliding = vh.ticks() end)
local why_last
local perch                                                -- on a moving car's roof, or hanging under an aircraft
local function fasten(ped, v, o, rot)
  try("ENTITY::ATTACH_ENTITY_TO_ENTITY", ped, v, 0, o, rot or vec(0, 0, 0), false, false, false, false, 2)
  return try("ENTITY::IS_ENTITY_ATTACHED", ped) == true
end
local function let_go(why, up)
  local q = perch
  if not q then return end
  perch, rest = nil, 0.3
  try("ENTITY::DETACH_ENTITY", q.ped, false, false)
  if try("ENTITY::DOES_ENTITY_EXIST", q.ped) then
    hold_body(q.ped, false)
    local v = there_is(q.veh) and speed_of(q.veh) or vec(0, 0, 0)
    try("ENTITY::SET_ENTITY_VELOCITY", q.ped, vec(v.x, v.y, v.z + (up or 0)))
    try("TASK::CLEAR_PED_TASKS", q.ped, false, false)
  end
  vh.emit("vi_emotes:pose", {cmd = "stop", ped = q.code})
  vh.emit("grapple:on", false)
  vh.log("grapple: off the vehicle (" .. why .. ")")
end
local function finish(why)
  why_last = why
  local f = pull
  pull, rest = nil, 0.3
  if not f then return end
  if f.sound then pcall(vh.audio.stop, f.sound) end                    -- the line goes quiet when he is off it
  if why == "boost" then sound("boost.wav", 0.9) end
  if why == "there" then settle = {t = 0.5, code = f.code} pose(f, "grap_land")
  elseif why == "boost" then pose(f, "grap_launch")
  else vh.emit("vi_emotes:pose", {cmd = "stop", ped = f.code}) end
  local on_cart = f.att
  if on_cart then try("ENTITY::DETACH_ENTITY", f.ped, false, false) end
  if on_cart then park() end
  if why == "there" and f.g.veh and there_is(f.g.veh) and (f.g.kind == "air" or len(speed_of(f.g.veh)) > 2) then
    if fasten(f.ped, f.g.veh, f.g.seat) then
      settle = nil
      perch = {ped = f.ped, veh = f.g.veh, g = f.g, code = f.code, t = 0}
      pose(perch, f.g.kind == "air" and "grap_hang" or "grap_land")
      vh.log("grapple: " .. (f.g.kind == "air" and "hanging under it, X climbs in" or "riding on top of it"))
      return nil
    end
    vh.log("grapple: could not hold on to the vehicle")
  end
  if try("ENTITY::DOES_ENTITY_EXIST", f.ped) then
    hold_body(f.ped, false)
    if why == "there" then
      try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", f.ped, f.g.land, false, false, false, 0.0)
      try("ENTITY::SET_ENTITY_VELOCITY", f.ped, vec(0, 0, -0.5))
      try("TASK::CLEAR_PED_TASKS", f.ped, false, false)
    elseif why == "boost" then
      local d = unit(vec(f.v.x, f.v.y, 0))
      try("ENTITY::SET_ENTITY_VELOCITY", f.ped, vec(d.x * 16, d.y * 16, 16))
    else
      local k = math.min(1, 14 / math.max(1, len(f.v)))
      try("ENTITY::SET_ENTITY_VELOCITY", f.ped, vec(f.v.x * k, f.v.y * k, f.v.z * k))
    end
  end
  vh.emit("grapple:on", false)
  if why == "boost" then
    if gliding and vh.ticks() - gliding < 1000 then           -- the glide carries him up and over, then opens
      vh.emit("glide:go", true)
      return nil
    end
    f.launch = 0.45 return f
  end
  vh.log(string.format("grapple: %s after %.1f s, %s, carrier gave %.0f%% of the speed", why, f.t, not f.going and "not moved" or f.placed and "placed" or "carried", (f.share or 0) * 100))
end
local function face(ped, d)
  if d.x * d.x + d.y * d.y < 0.01 then return end
  local h = atan2(-d.x, d.y)
  if h < 0 then h = h + 2 * math.pi end
  local f = try("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped)
  if f then                                                 -- the game counts in degrees or radians: see which
    local now, real = n("ENTITY::GET_ENTITY_HEADING", ped), atan2(-f.x, f.y)
    local function wrap(a) return (a + math.pi) % (2 * math.pi) - math.pi end
    if math.abs(wrap(math.rad(now) - real)) < math.abs(wrap(now - real)) then h = math.deg(h) end
  end
  try("ENTITY::SET_ENTITY_HEADING", ped, h)
end
local function fire(ped, g)
  local c = code(ped)
  if not c then return end
  vh.emit("grapple:on", true)                               -- flying ends here: two cannot move him
  pull = {ped = ped, code = c, g = g, t = 0, out = math.max(0.25, math.min(0.4, g.way / 140)), v = vec(0, 0, 0), over = false, boost = false}
  try("PED::SET_PED_CAN_RAGDOLL", ped, false)
  face(ped, sub(g.lip, n("ENTITY::GET_ENTITY_COORDS", ped, true)))
  local rise = unit(sub(g.at, n("ENTITY::GET_ENTITY_COORDS", ped, true))).z
  pose(pull, rise > 0.62 and "grap_aim_up" or "grap_aim")
  settle = nil
  sound("fire.wav", 0.9)
  vh.log(string.format("grapple: fired, %.0f m, %.0f m up", g.way, g.land.z - n("ENTITY::GET_ENTITY_COORDS", ped, true).z))
end
local function reel(f, dt, inp)
  local ped, g = f.ped, f.g
  f.t = f.t + dt
  if g.veh then
    if not there_is(g.veh) or not moving(g) then return finish("ended") end
    inp.boost = false
  end
  local p = n("ENTITY::GET_ENTITY_COORDS", ped, true)
  if ped ~= me() or not able(ped) or f.t > 7 then return finish("ended") end
  if inp.stop then return finish("let go") end
  cable(hand(ped), g.at, math.min(1, f.t / f.out), math.max(0, 1 - f.t / f.out) * 0.8)
  if not f.going then                                       -- wait for the line, then onto the carrier
    if f.t < f.out then return end
    hold_body(ped, true)
    f.going, f.sent, f.asked, f.got, f.secs, f.bad = true, 0, 0, 0, 0, 0
    f.att = ride(ped, p)
    f.placed = not f.att
    sound("impact.wav", 0.8)
    f.sound = sound("reel.wav", 0.8)
  end
  if f.att then p = try("ENTITY::GET_ENTITY_COORDS", cart, true) or p end
  if inp.boost then f.boost = true end
  local goal = f.over and g.land or g.lip
  local to = sub(goal, p)
  local d = len(to)
  local past = not g.veh and f.dir and dot(to, f.dir) < 0      -- a vehicle moves: only closeness counts there
  if not f.over and (d < (g.veh and 2.2 or 1.4) or past) then
    if f.boost then return finish("boost") end
    f.over, f.dir = true, nil
    pose(f, "grap_land")
    goal = g.land to = sub(goal, p) d = len(to)
  end
  if f.over and (d < (g.veh and 1.1 or 0.7) or (not g.veh and f.dir and dot(to, f.dir) < 0)) then return finish("there") end
  f.dir = f.dir or unit(to)
  local rise = f.over and -1 or unit(sub(g.at, p)).z
  if not f.over then
    f.move = f.move or (rise > 0.85 and "grap_zip_up" or rise > 0.45 and "grap_zip" or "grap_zip_flat")
    pose(f, f.move)
  end
  local top = f.boost and BOOSTED or SPEED
  local want = f.over and math.min(9, d * 6 + 2) or math.min(top, 10 + (f.t - f.out) * 70, d * 7 + 8)
  local dir = unit(to)
  if g.veh and f.over then want = math.min(16, d * 7 + 2) end
  if g.veh and f.t > f.out + 2.5 and d < 25 then            -- never quite caught up with it: finish the job
    vh.log(string.format("grapple: still %.1f m short of the vehicle, taken the rest of the way", d))
    return finish("there")
  end
  local ride_on = g.veh and speed_of(g.veh) or vec(0, 0, 0)    -- keep up with it
  f.v = vec(dir.x * want + ride_on.x, dir.y * want + ride_on.y, dir.z * want + ride_on.z)
  if f.att and f.sent > 8 then                              -- for the log: how much of the speed the carrier got
    f.asked, f.got, f.secs = f.asked + f.sent * dt, f.got + len(sub(p, f.last)), f.secs + dt
    if f.secs >= 0.25 then f.share = f.got / f.asked end
  end
  f.last = p
  if f.att then
    try("ENTITY::SET_ENTITY_VELOCITY", cart, f.v)
    f.sent = want
    return
  end
  local step = math.min(d, want * dt)                       -- no carrier: move him by hand
  try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, add(p, dir, step), false, false, false, 0.0)
  face(ped, dir)
end
-- Hanging or riding. X under an aircraft climbs to the pilot's door, throws the pilot out and takes the seat.
local function mix(a, b, t) return vec(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t) end
local complained = {}
local function ask(name, ...)                              -- as try, but says once when the game refuses the call
  local ok, r = pcall(n, name, ...)
  if ok then return r end
  if not complained[name] then complained[name] = true vh.log("grapple: " .. name .. " failed: " .. tostring(r)) end
end
local function pilot(q)                                    -- whoever sits at the front, else in any other seat
  for seat = -1, 3 do
    local d = ask("VEHICLE::GET_PED_IN_VEHICLE_SEAT", q.veh, seat)
    if d and d ~= q.ped and there_is(d) then return d, seat end
  end
end
local function seated(q) return ask("PED::IS_PED_IN_ANY_VEHICLE", q.ped, false, false, false) == true end
-- Hanging by one hand: the whole of him swings under that hand like a weight, pushed by how the aircraft speeds up,
-- turns and rushes through the air, with a little sway that never quite stops.
local HAND = vec(0.05, 0.13, 1.11)                          -- the raised hand, from his middle, in the grap_hang pose
local function units(ped)                                  -- what the game counts angles in
  local f = try("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped)
  local now = try("ENTITY::GET_ENTITY_HEADING", ped)
  if not f or not now then return 180 / math.pi end
  local real = atan2(-f.x, f.y)
  local function wrap(a) return (a + math.pi) % (2 * math.pi) - math.pi end
  return math.abs(wrap(now - real)) + 0.01 < math.abs(wrap(math.rad(now) - real)) and 1 or 180 / math.pi   -- degrees unless plainly not
end
local function swing(q, dt)
  if dt <= 0 then return q.at or q.g.seat end
  local w = q.sw
  if not w then
    local yaw_from, fw = vec(0, 0, 0), speed_of(q.veh)
    w = {a = 0.35, va = 0, b = 0.12, vb = 0, t = 0, v = fw, acc = yaw_from, unit = units(q.ped)}
    q.sw = w
    vh.log(string.format("grapple: swinging, the game counts in %s", w.unit > 2 and "degrees" or "radians"))
  end
  w.t = w.t + dt
  local v = speed_of(q.veh)
  local k = math.min(1, dt * 5)                             -- the pushes are smoothed: the game's speed reading jumps
  w.acc = vec(w.acc.x + ((v.x - w.v.x) / dt - w.acc.x) * k, w.acc.y + ((v.y - w.v.y) / dt - w.acc.y) * k, 0)
  w.v = v
  local o, x1, y1 = off(q.veh, vec(0, 0, 0)), off(q.veh, vec(1, 0, 0)), off(q.veh, vec(0, 1, 0))
  local right = o and x1 and unit(sub(x1, o)) or vec(1, 0, 0)
  local ahead = o and y1 and unit(sub(y1, o)) or vec(0, 1, 0)
  local going = dot(v, ahead)
  local push = math.max(-9, math.min(9, dot(w.acc, ahead))) + 0.004 * going * math.abs(going)
  local side = math.max(-9, math.min(9, dot(w.acc, right)))
  local rest_a, rest_b = -math.atan(push / 9.8), math.atan(side / 9.8)
  w.va = w.va + (-(w.a - rest_a) * 7 - w.va * 0.9 + 0.35 * math.sin(w.t * 2.3)) * dt
  w.vb = w.vb + (-(w.b - rest_b) * 7 - w.vb * 0.9 + 0.25 * math.sin(w.t * 1.7 + 1)) * dt
  w.a = math.max(-1.2, math.min(1.2, w.a + w.va * dt))
  w.b = math.max(-0.9, math.min(0.9, w.b + w.vb * dt))
  -- where his middle goes so that the hand stays on the line's end
  local x, y, z = HAND.x * math.cos(w.b) + HAND.z * math.sin(w.b), HAND.y, -HAND.x * math.sin(w.b) + HAND.z * math.cos(w.b)
  y, z = y * math.cos(w.a) - z * math.sin(w.a), y * math.sin(w.a) + z * math.cos(w.a)
  q.at = vec(q.g.skin.x - x, q.g.skin.y - y, q.g.skin.z - z)
  q.rot = vec(w.a * w.unit, w.b * w.unit, 0)
  if not w.told and w.t > 1 then                            -- once: did his body really tip
    local fw = try("ENTITY::GET_ENTITY_FORWARD_VECTOR", q.ped)
    if fw then w.told = true vh.log(string.format("grapple: swing asked %.0f degrees, his body %.0f", math.deg(w.a), math.deg(math.asin(math.max(-1, math.min(1, fw.z)))))) end
  end
  return q.at
end
local function climb_in(q)
  local d, door = pilot(q), vec(-1.3, 1.0, 0.0)
  if d then
    local at = try("ENTITY::GET_ENTITY_COORDS", d, true)
    local o = at and try("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", q.veh, at)
    if o then door = vec(o.x - 1.1, o.y, o.z) end
  end
  q.climb, q.t = {from = q.at or q.g.seat, under = vec(door.x, door.y, q.g.seat.z), door = door}, 0
  pose(q, "grap_zip_up")
  vh.log("grapple: climbing in")
end
local function on_vehicle(q, dt, inp)
  if q.ped ~= me() or try("ENTITY::IS_ENTITY_DEAD", q.ped) or mission then return let_go("ended") end
  if not there_is(q.veh) then return let_go("it is gone") end
  vh.emit("grapple:still", true)
  for _, c in ipairs({"INPUT_JUMP", "INPUT_COVER", "INPUT_ENTER"}) do try("PAD::DISABLE_CONTROL_ACTION", 0, vh.joaat(c), true) end
  q.t = q.t + dt
  local c = q.climb
  if c and c.thrown then                                    -- into the seat; he stays on the side until he is really in
    try("ENTITY::DETACH_ENTITY", q.ped, false, false)
    ask("TASK::CLEAR_PED_TASKS_IMMEDIATELY", q.ped, true, false)
    local d = pilot(q)
    if d then ask("TASK::CLEAR_PED_TASKS_IMMEDIATELY", d, true, false) end
    ask("PED::SET_PED_INTO_VEHICLE", q.ped, q.veh, -1)
    c.tries = (c.tries or 0) + 1
    if seated(q) then
      hold_body(q.ped, false)
      try("VEHICLE::SET_VEHICLE_ENGINE_ON", q.veh, true, true, false)
      try("VEHICLE::SET_HELI_BLADES_FULL_SPEED", q.veh)
      try("ENTITY::SET_ENTITY_VELOCITY", q.veh, c.going)
      perch, rest = nil, 0.5
      vh.emit("vi_emotes:pose", {cmd = "stop", ped = q.code})
      vh.emit("grapple:on", false)
      vh.log("grapple: in the pilot's seat, try " .. c.tries)
      return
    end
    fasten(q.ped, q.veh, c.door)                            -- not in yet: hold him there, do not drop him
    if c.tries >= 30 then
      vh.log(string.format("grapple: could not get into the seat (someone in it: %s, seat free: %s), hanging again",
        tostring(pilot(q) ~= nil), tostring(ask("VEHICLE::IS_VEHICLE_SEAT_FREE", q.veh, -1, false))))
      q.climb, q.t = nil, 0
      pose(q, "grap_hang")
    end
    return
  end
  if c then
    local u = math.min(1, q.t / 1.1)
    local at = u < 0.5 and mix(c.from, c.under, u * 2) or mix(c.under, c.door, u * 2 - 1)
    fasten(q.ped, q.veh, at)
    if u >= 1 then
      local d, seat = pilot(q)
      c.going, c.thrown = speed_of(q.veh), true
      vh.log("grapple: at the door, " .. (d and ("someone in seat " .. seat) or "found nobody to throw out"))
      if d then
        ask("TASK::CLEAR_PED_TASKS_IMMEDIATELY", d, true, false)
        local out, mid = off(q.veh, vec(c.door.x - 1.4, c.door.y, c.door.z)), off(q.veh, vec(0, 0, 0))
        if out and mid then
          try("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", d, out, false, false, false, 0.0)
          local w = unit(sub(out, mid))
          try("ENTITY::SET_ENTITY_VELOCITY", d, vec(c.going.x + w.x * 5, c.going.y + w.y * 5, c.going.z + 1))
        end
        sound("impact.wav", 0.8)
        vh.log("grapple: threw the pilot out")
      end
    end
    return
  end
  if inp.stop then return let_go("let go") end
  if q.g.kind == "air" then
    fasten(q.ped, q.veh, swing(q, dt), q.rot)
    local skin = off(q.veh, q.g.skin)
    if skin then cable(hand(q.ped), skin, 1, 0) end
    if inp.x and q.t > 0.3 then climb_in(q) end
    return
  end
  if inp.x and q.t > 0.3 then return let_go("jumped", 6) end
  if inp.walk and q.t > 0.3 then return let_go("walked off") end
  if q.t > 0.5 and len(speed_of(q.veh)) < 1.5 then return let_go("it stopped") end
end
local launch
local before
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
    vh.log("grapple: skin " .. s .. (known and " (Batman or Robin)" or " (not Batman or Robin: off)"))
  end
  return known
end
local function frame()
  local now = vh.ticks() / 1000
  local dt = before and now - before or 0
  before = now
  if dt <= 0 or dt > 0.5 then return end
  local pad, mouse = vh.pad() or {}, (vh.mouse and vh.mouse()) or {}
  local rb, z, b, zero = pad.rb or false, key("Z"), pad.b or false, key("0x30")
  local fired = (rb and not was.rb) or (z and not was.z)
  local let = fired or (b and not was.b)
  if zero and not was.zero then
    on = not on
    vh.log("grapple: " .. (on and "on" or "off"))
    if not on then
      finish("off") let_go("off")
      if launch then vh.emit("vi_emotes:pose", {cmd = "stop", ped = launch.code}) launch = nil end
    end
  end
  was.rb, was.z, was.b, was.zero = rb, z, b, zero
  rest = math.max(0, rest - dt)
  if launch then                                            -- after a boost: over the top, then into flight
    launch.launch = launch.launch - dt
    if launch.launch <= 0 then vh.emit("vi_emotes:pose", {cmd = "stop", ped = launch.code}) launch = nil vh.emit(gliding and vh.ticks() - gliding < 1000 and "glide:go" or "flight:go", true) end
  end
  local cross = pad.a or key("SPACE") or false
  if settle then
    if cross and not was.a and gliding and vh.ticks() - gliding < 1000 then   -- pressed just as he got there: launch all the same
      settle = nil
      was.a = cross
      vh.log("grapple: launched off the ledge")
      vh.emit("glide:go", true)
      return
    end
    settle.t = settle.t - dt
    if settle.t <= 0 or pull then
      if not pull then vh.emit("vi_emotes:pose", {cmd = "stop", ped = settle.code}) end
      settle = nil
    end
  end
  local held = was.a
  was.a = pad.a or key("SPACE") or false
  if perch then
    local walk = math.abs(pad.lx or 0) > 0.6 or math.abs(pad.ly or 0) > 0.6 or key("W") or key("A") or key("S") or key("D")
    return on_vehicle(perch, dt, {stop = let, x = was.a and not held, walk = walk})
  end
  if pull then
    vh.emit("grapple:still", true)
    pcall(try, "PAD::DISABLE_CONTROL_ACTION", 0, vh.joaat("INPUT_COVER"), true)
    local out = reel(pull, dt, {stop = let, boost = pad.a or key("SPACE")})
    if out then launch = out end
    if not pull and why_last == "boost" then vh.log("grapple: boosted over the edge") why_last = nil end
    return
  end
  shown = nil
  if not on then return end
  local ped = me()
  if not wearing(ped) then return end
  if (pad.lt or 0) > 0.5 or mouse.right or pad.left or not able(ped) or other_camera() then return end
  shown = aim(ped)
  if not shown then return end
  mark(shown)
  try("PAD::DISABLE_CONTROL_ACTION", 0, vh.joaat("INPUT_COVER"), true)   -- while the mark shows, RB is the grapnel
  if fired and rest == 0 then launch = nil fire(ped, shown) end
end
vh.on("mission_started", function() mission = true finish("mission") let_go("mission") end)
vh.on("mission_ended", function() mission = false end)
vh.on_unload(function() finish("mod closed") let_go("mod closed") if launch then vh.emit("vi_emotes:pose", {cmd = "stop", ped = launch.code}) end if settle then vh.emit("vi_emotes:pose", {cmd = "stop", ped = settle.code}) end end)
vh.log("grapple: ready, look at a ledge and press RB or Z (0 turns it off)")

vh.on_frame(frame)
