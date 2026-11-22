-- Level Devil no motor Defold padrao: substitutos das extensoes nativas que so existem no Android.
-- Roda em cada estado Lua logo depois das bibliotecas padrao (ver ldext.c). Edite a vontade.

local function join(...)
  local t = {}
  for i = 1, select('#', ...) do t[#t + 1] = tostring((select(i, ...))) end
  return table.concat(t, ' ')
end

-- tabela cujos campos desconhecidos viram funcoes que avisam uma vez e devolvem nil
local function stub_table(name, known)
  return setmetatable(known or {}, { __index = function(t, k)
    print('[ldext] ' .. name .. '.' .. tostring(k) .. ': sem substituto, devolve nil')
    local f = function() return nil end
    rawset(t, k, f)
    return f
  end })
end

-- usado pelo modulo de log do jogo (_modules/logging/logger.lua) e pelo leilao de anuncios
ExtensionUtility = stub_table('ExtensionUtility', {
  LOG_SEVERITY_USER_DEBUG = 0, LOG_SEVERITY_INFO = 1, LOG_SEVERITY_WARNING = 2, LOG_SEVERITY_ERROR = 3,
  log = function(...) if LDEXT_GAME_LOG then print('[jogo] ' .. join(...)) end end,
})
LDEXT_GAME_LOG = os.getenv('LDEXT_GAME_LOG') ~= nil

-- extensao nativa da biblioteca defold-event: le e troca a instancia de script atual.
-- O motor guarda essa instancia no global __dm_script_instance__.
event_context_manager = {
  get = function() return __dm_script_instance__ end,
  set = function(instance) __dm_script_instance__ = instance end,
}

-- DefOS (janela de desktop: cursor, tela cheia). No console a janela ja e a tela inteira.
defos = stub_table('defos', {
  set_cursor_visible = function() end,
  is_cursor_visible = function() return false end,
  is_fullscreen = function() return true end,
  toggle_fullscreen = function() end,
  set_fullscreen = function() end,
  is_mouse_in_view = function() return false end,
  on_mouse_enter = function() end,
  on_mouse_leave = function() end,
  set_cursor_locked = function() end,
  set_window_title = function() end,
})

-- Diagnostico (LDEXT_FPS=1): conta as chamadas de update() dos scripts e imprime a taxa a cada 5 s.
if os.getenv('LDEXT_FPS') then
  local calls, frames, last, clock = 0, 0, nil, os.clock
  local seen = {}
  setmetatable(_G, { __newindex = function(t, k, v)
    if k == 'update' and type(v) == 'function' and not seen[v] then
      local f = v
      v = function(self, dt)
        calls = calls + 1
        local now = socket and socket.gettime() or os.time()
        last = last or now
        if now - last >= 5 then
          print(string.format('[ldext] %.1f chamadas de update/s, dt=%.4f, cpu %.2fs', calls / (now - last), dt or 0, clock()))
          calls = 0; last = now
        end
        return f(self, dt)
      end
      seen[v] = true
    end
    rawset(t, k, v)
  end })
end

-- Avisos que so fazem sentido na loja do celular (avaliar o jogo, remover anuncios) e que so fecham
-- com clique: nao sao abertos. O jogo abre telas pelo modulo Monarch; aqui monarch.show e embrulhado.
local BLOCKED_SCREENS = { 'rateme', 'rate_me', 'removeads', 'remove_ads' }
local real_require = require
function require(name)
  local m = real_require(name)
  if name == 'monarch.monarch' and type(m) == 'table' and not rawget(m, '__ldext') then
    rawset(m, '__ldext', true)
    local show = m.show
    m.show = function(id, options, data, cb)
      local text = string.lower(tostring(id))
      if LDEXT_GAME_LOG then print('[ldext] monarch.show ' .. text) end
      for _, word in ipairs(BLOCKED_SCREENS) do
        if string.find(text, word, 1, true) then
          print('[ldext] tela nao aberta: ' .. text)
          if type(cb) == 'function' then cb() end
          return
        end
      end
      return show(id, options, data, cb)
    end
  end
  return m
end
