-- Started by BNG_LEVEL: goes straight to one map, with BNG_CAR also into a car (test hook the game leaves empty)
local M = {}
local started, driving = false, false
local spawn, menuTick = 0, 0
local function setting(name)
  local f = io.open('/temp/' .. name, 'r')
  local s = f and f:read('*l') or ''
  if f then f:close() end
  return s ~= '' and s or nil
end
M.onUpdate = function()
  if started then return end
  started = true
  -- the same way the main menu does it, so that all driving features (car selector, walking, traffic) are there
  setExtensionUnloadMode('test_singleLevel', 'manual')
  freeroam_freeroam.startFreeroam('/levels/' .. (setting('port_level.txt') or 'smallgrid') .. '/main.level.json', nil, nil, false)
end
M.onClientPostStartMission = function()
  if setting('port_car.txt') then spawn = 20 end
end
M.onVehicleSpawned = function()
  driving = true
  SFXSystem.setGlobalParameter('g_GameLoading', 0)
end
-- the map's own starting place; the middle of the map if it has none
local function spawnPlace()
  local ok, info = pcall(core_levels.getLevelByName, getCurrentLevelIdentifier())
  local name = ok and info and info.defaultSpawnPointName
  local o = name and scenetree.findObject(name)
  if not o then return vec3(0, 0, 0.3), quat(0, 0, 0, 1) end
  -- vehicles look backwards along the marker's direction, as in the game's own spawn code
  return vec3(o:getPosition()) + vec3(0, 0, 0.3), quat(0, 0, 1, 0) * quat(o:getRotation())
end
-- the game's menu keys take numpad 2 4 6 8 before the camera does: off while driving
local function menuKeysOff()
  menuTick = menuTick + 1
  if menuTick % 60 ~= 1 or not core_input_bindings or not core_input_actions then return end
  for name in pairs(core_input_actions.menuActionMapNames or {}) do
    local am = scenetree.findObject(name)
    if am and am.enabled then core_input_bindings.setMenuActionEnabled(false, nil, name) end
  end
end
M.onPreRender = function()
  if driving then menuKeysOff() end
  if spawn == 0 then return end
  spawn = spawn - 1
  if spawn > 0 then return end
  local pos, rot = spawnPlace()
  local ok, err = pcall(core_vehicles.spawnNewVehicle, setting('port_car.txt'), {pos = pos, rot = rot, autoEnterVehicle = true})
  if not ok then log('E', 'port', 'car not spawned: ' .. tostring(err)) end
end
return M
