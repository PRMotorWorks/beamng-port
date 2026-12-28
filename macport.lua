-- Started by run.sh: serves the game's own menu pages to the see-through web view of the Mac port (this Mac only)
local M = {}
local server
M.onExtensionLoaded = function()
  local f = io.open("/temp/port_ui.txt", "r")
  local port = f and tonumber(f:read("*l") or "")
  if f then f:close() end
  if not port then return end
  local ok, s = pcall(require('utils/wsUtils').createOrGetWS, '127.0.0.1', port, './', 'bng-ext-app-v1', '/ui/entrypoints/main/index.html', true, false)
  server = ok and s or nil
  log('I', 'macport', 'menu page server: ' .. tostring(ok) .. ' ' .. tostring(s))
end
M.onExtensionUnloaded = function() if server then BNGWebWSServer.destroy(server) server = nil end end
M.onUpdate = function() if server then server:getPeerEvents() end end
return M
