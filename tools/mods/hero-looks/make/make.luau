-- The Hero looks make script: builds Wes, Brendan, Rui, May and the Bodybuilder as the player's hero from the player's own Colosseum and XD discs (the mod holds no
-- game data and no programs). It runs in the port's safe script sandbox (docs/modding/building-from-the-disc.md): it reads the two discs and this
-- mod's own files and writes only into this mod's made/ folder, with the port's generic tools: disc entries, model_retarget (a body wearing the
-- motions of another model), picture and texture tools, and render_pictures (the game draws the figure's head for the 2D faces).
-- What it makes: per hero the folder of the mod's choice "hero": choices/hero/<hero>/fsys/<archive>/#<entry> (every archive entry on the XD disc
-- that holds the hero's model, found by the model's file id), data/people.json (the people-info rows and parts), textures/<name>.png (the faces and
-- the P*DA portrait), and heroes.json.
need_make_api(2)
-- (1.5.2) the port's make interface 6 (port 0.9.24): the heroes' own Colosseum battle motions, the arm inside the Snag Machine's sleeve and the own walk
-- after the Snag Machine is stolen. An older port has none of these (its MAKE_API is 1): there the script makes what 1.5.1 made for them.
local NEW = MAKE_API >= 6

local XD_ID = "GXXE01"
local PLAIN_DOL_SHA1 = "ff9e752ead9914af0b363ae6c831a34ccce189d2" -- the plain Pokemon XD (USA) main.dol

-- Looks decided (tester, 2026-11-30): full Colosseum height for everyone; Rui with the Snag Machine's arm piece only (no headset), May and Brendan
-- with Michael's full machine, Wes with his own. heroes.json lists them in this order.
local HEROES = {
  {id = "wes", name = "Wes", variant = "h100_full", scale = "1.0", closeUp = "0.75", body = "ken_b1", snag = false, own = "xd_ken_a1.pkx", kind = "trainer", cut = 840},
  {id = "brendan", name = "Brendan", variant = "h100_full", scale = "1.0", closeUp = "0.80", body = "agb_m_b1", snag = true, over = true, own = "xd_gba_rs_m_0101.pkx", kind = "copy", cut = 840},
  {id = "rui", name = "Rui", variant = "h100_arm", scale = "1.0", closeUp = "0.80", body = "hizuki_b1", snag = true, over = true, arm = true, visorArm = true, holdArms = true, kind = "retarget", cut = 970},
  {id = "bodybuilder", name = "Bodybuilder", variant = "h100_arm", scale = "0.85", closeUp = "0.60", body = "niku_m_b1", snag = true, arm = true, visorArm = true, kind = "retarget", cut = 840},
  {id = "may", name = "May", variant = "h100_full", scale = "1.0", closeUp = "0.80", body = "agb_f_b1", snag = true, over = true, own = "xd_gba_rs_f_0101.pkx", kind = "copy", cut = 900},
}

-- the files taken off the discs: (archive, the models' names)
local COLO_SOURCES = {
  {"world_map.fsys", {"bike_hizuki"}},
  {"field_common.fsys", {"hizuki_b1", "ken_b1"}},
  {"people_archive.fsys", {"hizuki_a1", "agb_f_b1", "agb_m_b1", "niku_m_b1"}},
}
local XD_SOURCES = {
  {"field_common.fsys", {"rinto_0000","mana_0000"}},
  {"people_archive.fsys", {"rinto_1000", "rinto_2000", "rinto_0100", "rinto_1100", "rinto_2100"}},
}
local XD_PKX = {"pkx_rinto_0101", "pkx_rinto_1101", "pkx_rinto_2101", "pkx_rinto_1102", "pkx_rinto_2102", "pkx_hizuki_a1", "pkx_ken_a1",
  "pkx_gba_rs_f_0101", "pkx_gba_rs_m_0101"}
-- the hero's six field / close-up models and the five battle archives
local MODELS = {"rinto_0000", "rinto_0100", "rinto_1000", "rinto_1100", "rinto_2000", "rinto_2100"}
local BATTLE = {"pkx_rinto_0101.fsys", "pkx_rinto_1101.fsys", "pkx_rinto_2101.fsys", "pkx_rinto_1102.fsys", "pkx_rinto_2102.fsys"}
local BATTLE_N = {"0101", "1101", "2101", "1102", "2102"}
local THROW_N = {"0101", "1101", "2101"}
-- (1.5.2) Colosseum's battle models of Rui and Wes (the XD disc has them too), and which of their own motions play where Michael's would: Michael's
-- motion (55 waiting, 58 / 59 won, 60 / 61 lost, 62 the Snag Ball throw, 63 noticing a Shadow Pokemon) = the model's own,
-- then its clock (the frame here : the frame of the own motion): the effects, the camera and the ball keep XD's times, so Wes holds his arm out as long as the
-- energy gathers and lets go when XD's ball flies; Rui's notice runs at its own speed.
-- scale = the close-ups' size (the camera is fixed at Michael's face, and she stands upright there while he bends his knees).
local OWN_BATTLE = {
  rui = {name = "hizuki_a1", pkx = "xd_hizuki_a1.pkx",
    battle = "55=1; 58=3; 59=3; 60=6; 61=6", ease = 1, scale = "0.68",
    closeUp = "63=2 0:0 12:0 72:60 85:60"},
  wes = {name = "ken_a1", pkx = "xd_ken_a1.pkx",
    closeUp = "62=10 0:0 16:16 84:47 97:62 108:71 115:75 150:110"},
}
local AURA_N = {"1102", "2102"}
-- Wes's own battle model: where each of Michael's section joints goes (his joint number, then the body's)
local WES_PLACES = {1, 34, 2, 25, 4, 34, 5, 34, 6, 1, 7, 2, 12, 50, 13, 56}

-- the 2D faces (chara_big 200x150, chara_small 103x75: each a head turned to one side) and the P*DA portrait (mailopen_menu.fsys, 130x320)
local FACE_TEXTURES = {
  {name = "tex1_200x150_c818fe1d54bc7ffc_63d77e39b11e06ef_9", w = 200, h = 150, left = false},
  {name = "tex1_200x150_02775c5b09a375fc_1390ce3bffd5c675_9", w = 200, h = 150, left = true},
  {name = "tex1_103x75_56129bd072dc33fc_d068d9176a953862_9", w = 103, h = 75, left = false},
  {name = "tex1_103x75_c63ee81fb49bc96a_c06886afa01c00cd_9", w = 103, h = 75, left = true},
}
local PDA_STEM = "tex1_130x320_1078220c4b4f08dd_ed82f6d6c2d22d50_9"

-- ---- The discs ----------------------------------------------------------------------------------------------------------------------------
local colo = disc.extra("colosseum")
local cid = colo.id()
if cid ~= "GC6E01" and cid ~= "GC6P01" then
  fail_disc("This disc image is " .. cid .. ", but the hero looks need Pokemon Colosseum (GC6E01, USA, or GC6P01, Europe).")
end
if disc.id() ~= XD_ID then
  fail_disc("This disc image is " .. disc.id() .. ", but the hero looks need Pokemon XD (GXXE01, USA).")
end
if disc.dol_sha1() ~= PLAIN_DOL_SHA1 then
  fail_disc("This is a changed copy of Pokemon XD (main.dol SHA-1 " .. disc.dol_sha1() .. "). The hero looks are made from the plain game: choose the unchanged disc on the Disc page.")
end
log("making the hero looks from discs " .. cid .. " + " .. disc.id())

local function baseOf(name) -- the file name after the last "/"
  for i = #name, 1, -1 do
    if string.byte(name, i) == 47 then return string.sub(name, i + 1) end
  end
  return name
end
local function baseNames(d)
  local m = {}
  for _, name in ipairs(d.list("")) do m[string.lower(baseOf(name))] = name end
  return m
end
local coloFiles, xdFiles = baseNames(colo), baseNames(disc)

-- ---- The source models ----------------------------------------------------------------------------------------------------------------------
local models = {}
local function take(d, files, tag, list)
  for _, source in ipairs(list) do
    local file = files[source[1]]
    if file == nil then fail_disc(source[1] .. " is not on the " .. (tag == "co" and "Colosseum" or "XD") .. " disc.") end
    local wanted = {}
    for _, n in ipairs(source[2]) do wanted[n] = true end
    for _, e in ipairs(d.entries(file) or {}) do
      -- by full name where the archive has one (XD's people_archive has a second "rinto_1100": rinto_1103.dat), else by name; the first match
      if e.type == 2 and wanted[e.name] and (e.full == "" or string.lower(e.full) == e.name .. ".dat") and models[tag .. "_" .. e.name .. ".dat"] == nil then
        models[tag .. "_" .. e.name .. ".dat"] = d.extract(file, e.index)
      end
    end
  end
end
take(colo, coloFiles, "co", COLO_SOURCES)
take(disc, xdFiles, "xd", XD_SOURCES)
for _, n in ipairs(XD_PKX) do
  local file = xdFiles[n .. ".fsys"]
  if file == nil then fail_disc(n .. ".fsys is not on the XD disc.") end
  for _, e in ipairs(disc.entries(file) or {}) do
    if e.type == 15 then
      models["xd_" .. string.sub(n, 5) .. ".pkx"] = disc.extract(file, e.index)
      break
    end
  end
end

-- every archive of the XD disc: the entries holding the hero's models, by the model's file id; the five battle archives' model entry
local idOfModel, nIds = {}, 0
do
  local file = xdFiles["people_archive.fsys"]
  if file == nil then fail_disc("people_archive.fsys is not on the XD disc.") end
  for _, e in ipairs(disc.entries(file) or {}) do
    for _, m in ipairs(MODELS) do
      if string.lower(e.full) == m .. ".dat" or (e.full == "" and e.name == m) then
        if idOfModel[e.id] == nil then nIds = nIds + 1 end
        idOfModel[e.id] = m
      end
    end
  end
end
if nIds ~= 6 then fail_disc("The hero's models were not all found in people_archive.fsys on the XD disc.") end

local places = {} -- model key -> {{archive, entry}...}
local function addPlace(key, archive, index)
  if places[key] == nil then places[key] = {} end
  table.insert(places[key], {archive, index})
end
local isBattle = {}
for _, b in ipairs(BATTLE) do isBattle[b] = true end
do
  local bases = {}
  for base in pairs(xdFiles) do table.insert(bases, base) end
  table.sort(bases)
  for i, base in ipairs(bases) do
    if #base >= 6 and string.sub(base, -5) == ".fsys" then
      local battle = isBattle[base] == true
      for _, e in ipairs(disc.entries(xdFiles[base]) or {}) do
        if battle and e.type == 15 then
          addPlace("battle_" .. string.sub(base, 11, 14), base, e.index)
          battle = false
        end
        local m = idOfModel[e.id]
        if m ~= nil then addPlace(m, base, e.index) end
      end
    end
  end
end
for _, m in ipairs(MODELS) do
  if places[m] == nil then fail_disc("No place for " .. m .. " found on the XD disc.") end
end
for _, n in ipairs(BATTLE_N) do
  local p = places["battle_" .. n]
  if p == nil or #p ~= 1 then fail_disc("The hero's battle model pkx_rinto_" .. n .. ".fsys was not found on the XD disc.") end
end

-- ---- One hero ---------------------------------------------------------------------------------------------------------------------------
local function jsonList(values, ind)
  local s = "[\n"
  for k, v in ipairs(values) do
    s = s .. ind .. " " .. (v == false and "null" or tostring(v)) .. (k < #values and ",\n" or "\n")
  end
  return s .. ind .. "]"
end

-- The model file inside a battle model (a pkx: header, sections, particles, model)
local function modelOf(pkx)
  local function up(n) return n + (-n) % 32 end
  local at = up(0x84 + 0xD0 * be32(pkx, 0x10))
  at = at + up(be32(pkx, 8))
  return string.sub(pkx, at + 1, at + be32(pkx, 0))
end

-- The hero's files: file key ("rinto_0000", "battle_0101") -> bytes, and the people-info text.
local function makeHero(h)
  local body = models["co_" .. h.body .. ".dat"]
  if body == nil then fail("The model " .. h.body .. " was not found.") end
  local function m(name)
    local v = models[name]
    if v == nil then fail("The model " .. name .. " was not found.") end
    return v
  end
  local attach = h.snag and (h.arm and "arm" or "full") or "none"
  local over = NEW and h.over == true
  local own = NEW and OWN_BATTLE[h.id] or nil
  local ownBody = own and modelOf(m(own.pkx)) or nil
  local files = {}
  files["rinto_0000"] = model.retarget{body = body, body_name = h.body, donor = m("xd_rinto_0000.dat"), donor_key = "0000", native_field = true, attach = "none", scale = h.scale}.model
  -- Michael's battle models, each with the Snag Machine where his style wears it (1101 / 1102; 2101 / 2102 only for Rui's look). Wes, May and Brendan
  -- keep their own XD battle models and throws; Rui: the body with Michael's battle motions, her arms held in the aura-reading look.
  local jobs = {}
  if h.kind == "retarget" then
    for _, n in ipairs(THROW_N) do
      table.insert(jobs, {pkx = m("xd_rinto_" .. n .. ".pkx"), key = "b" .. n,
        attach = h.snag and (string.sub(n, 1, 1) == "1" or h.visorArm == true), hold_arms = h.holdArms == true,
        own_motions = own and own.battle, ease_from = own and own.ease})
    end
  end
  local r = model.retarget{body = body, body_name = h.body, donor = m("xd_rinto_1000.dat"), donor_key = "1000", native_field = true, attach = attach, attach_over = over, scale = h.scale, jobs = not own and jobs or nil}
  files["rinto_1000"] = r.model
  if own and #jobs > 0 then -- her battle model's body, more detailed than the field one
    r = model.retarget{body = ownBody, body_name = own.name, donor = m("xd_rinto_1000.dat"), donor_key = "1000", attach = attach, attach_over = over, scale = h.scale, jobs = jobs}
  end
  if h.kind == "retarget" then
    for k, n in ipairs(THROW_N) do files["battle_" .. n] = r.jobs[k] end
  else
    for _, n in ipairs(THROW_N) do
      local key = "battle_" .. n
      if h.kind == "trainer" then
        files[key] = model.battle_from_own(m(h.own), m("xd_rinto_" .. n .. ".pkx"), m("xd_gba_rs_m_0101.pkx"), WES_PLACES)
      else
        files[key] = m(h.own)
      end
    end
  end
  -- the close-up that reads a Shadow Pokemon's aura (1102; 2102 in the visor look): Michael's own motion for every hero. Its camera is fixed at
  -- Michael's face, so a taller hero is made smaller for this one shot (closeUp), or the camera ends on the chest (2026-12-25)
  local aura = {}
  for _, n in ipairs(AURA_N) do
    table.insert(aura, {pkx = m("xd_rinto_" .. n .. ".pkx"), key = "b" .. n,
      attach = h.snag and (string.sub(n, 1, 1) == "1" or h.visorArm == true), hold_arms = h.holdArms == true,
      own_motions = own and own.closeUp})
  end
  local c = model.retarget{body = ownBody or body, body_name = own and own.name or h.body, donor = m("xd_rinto_1000.dat"), donor_key = "1000", attach = attach,
    attach_over = over, scale = own and own.scale or h.closeUp, jobs = aura}
  for k, n in ipairs(AURA_N) do files["battle_" .. n] = c.jobs[k] end
  -- the visor style: Michael's own rinto_2000 motions; Rui: the same Snag Machine as on her 1000 (never Michael's headset: tester, 2026-11-30)
  -- (Michael's visor model is bound standing, not in a T pose like his others: its arms and legs would not move without the T-bound rinto_0000's rest pose)
  files["rinto_2000"] = model.retarget{body = body, body_name = h.body, donor = m("xd_rinto_2000.dat"), donor_key = "2000", native_field = NEW, attach_over = over,
    rest_from = m("xd_rinto_0000.dat"), rest_key = "0000",
    attach = h.visorArm and attach or "none", attach_from = h.visorArm and m("xd_rinto_1000.dat") or nil, scale = h.scale}.model
  for _, n in ipairs({"0100", "1100", "2100"}) do
    local sn = n == "1100" and h.snag
    files["rinto_" .. n] = model.retarget{body = body, body_name = h.body, donor = m("xd_rinto_" .. n .. ".dat"), donor_key = n, attach_over = over,
      attach = sn and attach or "none", attach_from = sn and m("xd_rinto_1000.dat") or nil, scale = h.scale}.model
  end
  -- people-info rows: only the head / chest joints (and the close-ups' speak / blink parts); walk / run lengths and the rest stay Michael's.
  -- _rows: which of Michael's models each row is for (the game finds the row by the model's id); _parts: per Michael model, his joint number -> the
  -- hero's (the joint of the same role, or of the nearest role joint up his tree)
  local rows = {{"#7", "rinto_0000", false}, {"#9", "rinto_1000", false}, {"#254", "rinto_2000", false},
    {"#8", "rinto_0100", true}, {"#10", "rinto_1100", true}, {"#241", "rinto_2100", true}}
  local nc = {31, 30, false}
  local sb = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0}
  local j = "{\n \"_note\": \"hero look: the hero people-info rows (rinto_0000 #7, rinto_1000 #9, rinto_2000 #254) and the close-ups (rinto_0100 #8, rinto_1100 #10, rinto_2100 #241)\",\n \"_rows\": {\n"
  for r2, row in ipairs(rows) do
    j = j .. "  \"" .. row[1] .. "\": \"" .. row[2] .. "\"" .. (r2 < #rows and ",\n" or "\n")
  end
  j = j .. " },\n \"_parts\": {\n"
  local parts = {}
  for _, n in ipairs({"0000", "1000", "2000", "0100", "1100", "2100"}) do
    local v = model.part_map(body, h.body, m("xd_rinto_" .. n .. ".dat"), n)
    table.insert(parts, "  \"rinto_" .. n .. "\": " .. jsonList(v, "  "))
  end
  j = j .. table.concat(parts, ",\n") .. "\n },\n \"peopleInfoData\": {\n"
  for r2, row in ipairs(rows) do
    j = j .. "  \"" .. row[1] .. "\": {\n"
    j = j .. "   \"neckIndex, chestIndex, unk3\": " .. jsonList(nc, "   ")
    if row[3] then j = j .. ",\n   \"speakParts, blinkParts, unk33\": " .. jsonList(sb, "   ") end
    j = j .. "\n  }" .. (r2 < #rows and ",\n" or "\n")
  end
  j = j .. " }\n}"
  return files, j
end

-- where the later scooter's jets go on the bike: under the sidecar and both sides of the rear wheel, seen from the passenger's seat
local JETS = {{5.06,0.81,0.45},{-4.22,-0.09,-8.35},{-6.54,-0.09,-8.99}}
-- Colosseum's world map bike already contains its riders. Keep the original
-- joints, materials and motion data. XD asks for loop 8 in a 155-slot table.
-- jets (solo only): the later scooter's three jets hang on joints jets .. jets+2; on the bike those are joints of the removed passenger, so the
-- passenger's joints become still points at the bottom of the bike's wheels: front, and both sides of the rear.
local function worldBike(bytes, solo, jets)
  local function u32(at)
    if at < 0 or at+4 > #bytes then fail("Truncated world map model") end
    local a,b,c,d = string.byte(bytes,at+1,at+4)
    return ((a*256+b)*256+c)*256+d
  end
  local function be(n)
    return string.char(math.floor(n/16777216)%256, math.floor(n/65536)%256, math.floor(n/256)%256, n%256)
  end
  local function bf(x) -- a number as the four bytes of a float
    if x == 0 then return be(0) end
    local e, v = 127, math.abs(x)
    while v >= 2 do v, e = v/2, e+1 end
    while v < 1 do v, e = v*2, e-1 end
    return be((x < 0 and 2147483648 or 0) + e*8388608 + math.floor((v-1)*8388608+0.5))
  end
  local size, count = u32(4), u32(8)
  local pub = 32+size+4*count
  if u32(0) ~= #bytes or u32(12) ~= 1 or u32(16) ~= 0 or pub+8 > #bytes then fail("Unexpected world map header") end
  local function ptr(off)
    local v = u32(32+off)
    if v >= size then fail("Invalid bike reference") end
    return v
  end
  local model = ptr(ptr(u32(pub)))
  local body, extra, reloc = string.sub(bytes,33,32+size), "", {}
  for i = 1,3 do
    local at = model + i*4
    local list = ptr(at)
    if list ~= 0 then
      local pose = ptr(list)
      body = string.sub(body,1,at)..be(size+#extra)..string.sub(body,at+5)
      for j = 0,154 do table.insert(reloc,be(size+#extra+4*j)) end
      extra = extra..string.rep(be(pose),155)..be(0)
    end
  end
  local original = string.sub(bytes,33+size,pub)
  if solo then
    -- Remove the passenger display list only. Keep all joint indices and the original sidecar.
    local function nodeAt(root, child, sibling, index)
      local queue = {root}
      for i=0,index do
        local j = table.remove(queue)
        if not j then fail("Missing sidecar") end
        if i == index then return j end
        for _, off in ipairs({sibling,child}) do
          local v=ptr(j+off)
          if v~=0 then table.insert(queue,v) end
        end
      end
      return 0
    end
    local seat = nodeAt(ptr(model),8,12,37)+16
    if ptr(seat)==0 then fail("Missing passenger mesh") end
    body=string.sub(body,1,seat)..be(0)..string.sub(body,seat+5)
    local keep={}
    for i=0,count-1 do
      local at=u32(32+size+4*i)
      if at~=seat then table.insert(keep,be(at)) end
    end
    if #keep~=count-1 then fail("Invalid passenger reference") end
    if jets then
      -- The passenger's joints, 38 to 87 below the seat and 88 to 90 beside it (what the hands reach for): still ones instead, as many, so every other
      -- joint keeps its number. Their motions go with them: as many empty ones.
      local pose = nodeAt(ptr(ptr(model+4)),0,4,37)
      if ptr(seat-8)==0 or ptr(seat-4)==0 or ptr(pose)==0 or ptr(pose+4)==0 then fail("Missing passenger joints") end
      local function link(at,to) body=string.sub(body,1,at)..be(to)..string.sub(body,at+5) end
      local function chain(child,sibling,node,nextAt,bytes)
        link(child,size+#extra)
        link(sibling,size+#extra+50*node)
        for j=38,90 do
          local at=size+#extra
          local follows = j~=87 and j<90
          if follows then table.insert(reloc,be(at+nextAt)) end
          extra=extra..bytes(j,follows and at+node or 0)
        end
      end
      -- (the seat stands turned by 0.27 at 7.5 / 0.09 / -4.08; the points are given in the seat's own space)
      local points = {[jets]=JETS[1],[jets+1]=JETS[2],[jets+2]=JETS[3]}
      chain(seat-8,seat-4,64,12,function(j,after)
        local t=points[j] or JETS[1]
        return string.rep(be(0),3)..be(after)..be(0)..be(0)..bf(-0.27)..be(0)..string.rep(be(0x3f800000),3)..bf(t[1])..bf(t[2])..bf(t[3])..be(0)..be(0)
      end)
      chain(pose,pose+4,20,4,function(j,after) return be(0)..be(after)..string.rep(be(0),3) end)
    end
    count=#keep
    original=table.concat(keep)
  end
  -- XD attaches dust to passenger joints 166/170 or 170/174. The original
  -- bike has only 148. Append static nodes below the root after all animated
  -- children so original animation indices and the driver's pose stay intact.
  if not solo then
    local last = ptr(ptr(model)+8)
    if last==0 or ptr(last+12)~=0 then fail("Unexpected bike root") end
    local link=last+12
    body=string.sub(body,1,link)..be(size+#extra)..string.sub(body,link+5)
    local keep,inserted={},false
    for i=0,count-1 do
      local at=u32(32+size+4*i)
      if at>link and not inserted then table.insert(keep,be(link)) inserted=true end
      table.insert(keep,be(at))
    end
    if not inserted then table.insert(keep,be(link)) end
    original=table.concat(keep)
    count=count+1
    for j=148,174 do
      local at=size+#extra
      if j<174 then table.insert(reloc,be(at+12)) end
      -- Identity scale, on the road under the rear of the bike.
      extra=extra..string.rep(be(0),3)..be(j<174 and at+64 or 0)..string.rep(be(0),4)..
            string.rep(be(0x3f800000),3)..be(0)..be(0)..be(0xc1300000)..be(0)..be(0)
    end
  end
  local added = #extra+4*#reloc+#original-(pub-32-size)
  return be(#bytes+added)..be(size+#extra)..be(count+#reloc)..string.sub(bytes,13,32)..body..extra..
         original..table.concat(reloc)..string.sub(bytes,pub+1)
end

-- The scooter XD's hero rides from the middle of the story on, one model per look: the first of the three joints its jets hang on.
local FIRST_JET = {scooter_4100 = 0x50, scooter_5100 = 0x54, scooter_6100 = 0x57}

local function makeRides(dir,h)
  local bike, pair
  if h.id=="wes" then
    local vehicle=models["co_bike_hizuki.dat"]
    bike=worldBike(vehicle,true)
    pair=worldBike(model_fit_rider(vehicle,"bike_hizuki",models["xd_mana_0000.dat"],"mana_0000"),false)
  end
  for _, e in ipairs(disc.entries(xdFiles["worldmap_char.fsys"])) do
    if h.id == "wes" and (e.name == "scooter_0100" or e.name == "scooter_2100") then
      out.write(dir.."fsys/worldmap_char.fsys/#"..e.index,bike)
    elseif h.id == "wes" and FIRST_JET[e.name] then
      out.write(dir.."fsys/worldmap_char.fsys/#"..e.index,worldBike(models["co_bike_hizuki.dat"],true,FIRST_JET[e.name]))
    elseif pair and (e.name=="scooter_1100" or e.name=="scooter_3100") then
      out.write(dir.."fsys/worldmap_char.fsys/#"..e.index,pair)
    elseif e.type == 2 and (string.sub(e.name,1,8) == "scooter_" or e.name == "mckyogre_1100") then
      local bytes = model_fit_rider(disc.extract(xdFiles["worldmap_char.fsys"],e.index),e.name,models["co_"..h.body..".dat"],h.body)
      out.write(dir.."fsys/worldmap_char.fsys/#"..e.index,bytes)
    end
  end
  -- The story scene also calls motion 75, so retain its own vehicle and camera timing.
  for _, archive in ipairs({"D3_out.fsys","people_archive.fsys"}) do
    local path=xdFiles[string.lower(archive)]
    for _,e in ipairs(disc.entries(path)) do
      if e.type==2 and e.name=="scooter_2100" then
        local fitted=model_fit_rider(disc.extract(path,e.index),e.name,models["co_"..h.body..".dat"],h.body)
        out.write(dir.."fsys/"..archive.."/#"..e.index,fitted)
      end
    end
  end
end

-- Check the whole roster before writing the first choice. Stable IDs are used by existing saves.
local registered = {}
for _, h in ipairs(HEROES) do
  if h.id == "" or registered[h.id] or h.id == "michael" then fail("Invalid or repeated hero ID " .. h.id) end
  registered[h.id] = true
  if h.kind ~= "trainer" and h.kind ~= "copy" and h.kind ~= "retarget" then fail("Unknown battle style for " .. h.id) end
  if h.kind ~= "retarget" and not models[h.own] then fail("Missing battle model for " .. h.id) end
  if not models["co_" .. h.body .. ".dat"] then fail("Missing field model for " .. h.id) end
end
for k, h in ipairs(HEROES) do
  local files, people = makeHero(h)
  local dir = "choices/hero/" .. h.id .. "/"
  out.write(dir .. "data/people.json", people)
  makeRides(dir,h)
  for key, bytes in pairs(files) do
    for _, place in ipairs(places[key]) do
      -- (1.4.2) the European copies of an archive (field_common_fr.fsys ..., read with a language pack) go into games/xd/ of the choice: Pokemon XG
      -- (which reads the same files otherwise) has no such archives and no language packs, so it never reads them (port 0.9.3: games/ inside a choice)
      local lang = #place[1] > 8 and string.sub(place[1], -8, -8) == "_" and string.sub(place[1], -5) == ".fsys" and string.sub(place[1], -7, -6) or ""
      local sub = (lang == "fr" or lang == "ge" or lang == "it" or lang == "sp") and "games/xd/" or ""
      out.write(dir .. sub .. "fsys/" .. place[1] .. "/#" .. place[2], bytes)
    end
  end
  progress(k, #HEROES, h.id .. "/" .. h.variant)
end

local hj = "{\n \"heroes\": [\n"
for k, h in ipairs(HEROES) do
  hj = hj .. "  {\"id\": \"" .. h.id .. "\", \"name\": \"" .. h.name .. "\", \"variants\": [\"" .. h.variant .. "\"]}" .. (k < #HEROES and ",\n" or "\n")
end
out.write("heroes.json", hj .. " ]\n}\n")

-- ---- The faces (Michael's 2D pictures) and the P*DA portrait --------------------------------------------------------------------------------
-- The game's own code draws each hero's head (render_pictures: the mod on, the hero chosen, from either side and from the front); the pictures are
-- cut like Michael's. Without the game's program the heroes are still made: only the faces stay Michael's.
local pdaOriginal = nil
do
  local file = xdFiles["mailopen_menu.fsys"]
  local bytes = file ~= nil and disc.read(file) or nil
  if bytes ~= nil then pdaOriginal = texture.find("mailopen_menu.fsys", bytes, PDA_STEM, 130, 320) end
  if pdaOriginal == nil then log("faces: the P*DA picture could not be read from the disc") end
end

local function makeFaces(h)
  local items = {
    {spec = "trainer:1:head=28/8", name = "face_left"},
    {spec = "trainer:1:head=-28/8", name = "face_right"},
  }
  if pdaOriginal ~= nil then
    table.insert(items, {spec = "trainer:1:head=0/3", name = "pda_a"})
    table.insert(items, {spec = "trainer:1:head=12/3", name = "pda_b"})
    table.insert(items, {spec = "trainer:1:head=-12/3", name = "pda_c"})
  end
  local r = render.pictures{choices = {hero = h.id}, items = items, size = 1024}
  if not r.ok then return r.why end
  local pics = r.pictures
  if picture.size(pics.face_left).width == 0 or picture.size(pics.face_right).width == 0 then return "no head picture came out" end
  local dest = "choices/hero/" .. h.id .. "/textures/"
  for _, t in ipairs(FACE_TEXTURES) do
    local pic = picture.fit(t.left and pics.face_left or pics.face_right, t.w * 2, t.h * 2, h.cut)
    local png = picture.png(pic)
    if png == nil then return "an empty head picture" end
    out.write(dest .. t.name .. ".png", png)
  end
  if pdaOriginal ~= nil then -- the P*DA's portrait: the hero in the original's three frames
    local png = picture.png(picture.frames(pdaOriginal, {pics.pda_a, pics.pda_b, pics.pda_c}))
    if png == nil then return "the P*DA picture could not be made" end
    out.write(dest .. PDA_STEM .. ".png", png)
  end
  return nil
end
for k, h in ipairs(HEROES) do
  progress(k - 1, #HEROES, "faces/" .. h.id)
  local why = makeFaces(h)
  if why ~= nil then log("The face pictures of " .. h.name .. " were not made: " .. why) end
end

result_info{
  count = #HEROES, unit = "hero", units = "heroes",
  description = "Player models built from your discs. See heroes.json for this roster.",
}
