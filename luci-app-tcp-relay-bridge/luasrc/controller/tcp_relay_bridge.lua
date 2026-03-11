-- luci-app-tcp-relay-bridge: Lua controller
-- Registers menu entries and provides JSON API for JS views

module("luci.controller.tcp_relay_bridge", package.seeall)

local http   = require "luci.http"
local json   = require "luci.jsonc"
local sys    = require "luci.sys"

local CONFIG_PATH = "/etc/tcp-relay-bridge/config.json"
local STATUS_PATH = "/tmp/tcp-relay-bridge.status.json"

-- ── Menu registration ──────────────────────────────────────────────────────

function index()
    local page = entry(
        {"admin", "services", "tcp-relay-bridge"},
        firstchild(),
        _("TCP Relay Bridge"),
        60
    )
    page.dependent = false
    page.acl_depends = { "luci-app-tcp-relay-bridge" }

    entry({"admin","services","tcp-relay-bridge","overview"},
        view("tcp-relay-bridge/overview"), _("状态监控"), 10)

    entry({"admin","services","tcp-relay-bridge","servers"},
        view("tcp-relay-bridge/servers"),  _("本地服务器"), 20)

    entry({"admin","services","tcp-relay-bridge","channels"},
        view("tcp-relay-bridge/channels"), _("通道映射"), 30)

    entry({"admin","services","tcp-relay-bridge","remote"},
        view("tcp-relay-bridge/remote"),   _("远程任务"), 40)

    -- API endpoints (leaf = no child routing)
    local api = {"admin","services","tcp-relay-bridge","api"}

    local e
    e = entry(api_path(api,"get_config"),  call("api_get_config"));  e.leaf = true
    e = entry(api_path(api,"set_config"),  call("api_set_config"));  e.leaf = true
    e = entry(api_path(api,"get_status"),  call("api_get_status"));  e.leaf = true
    e = entry(api_path(api,"restart"),     call("api_restart"));     e.leaf = true
    e = entry(api_path(api,"start"),       call("api_start"));       e.leaf = true
    e = entry(api_path(api,"stop"),        call("api_stop"));        e.leaf = true
end

-- helper: append a segment to a path table (non-destructive)
function api_path(base, seg)
    local t = {}
    for _, v in ipairs(base) do t[#t+1] = v end
    t[#t+1] = seg
    return t
end

-- ── API: GET /api/get_config ───────────────────────────────────────────────

function api_get_config()
    http.prepare_content("application/json")
    local f = io.open(CONFIG_PATH, "r")
    if f then
        http.write(f:read("*a"))
        f:close()
    else
        http.write('{"error":"config file not found","local_servers":[],"remote_pulls":[],"remote_pushs":[],"channel_mappings":[]}')
    end
end

-- ── API: POST /api/set_config ─────────────────────────────────────────────

function api_set_config()
    http.prepare_content("application/json")

    local body = http.content()
    if not body or #body == 0 then
        http.status(400, "Bad Request")
        http.write('{"error":"empty body"}')
        return
    end

    -- Validate: must be parseable JSON with required keys
    local cfg = json.parse(body)
    if not cfg then
        http.status(400, "Bad Request")
        http.write('{"error":"invalid JSON"}')
        return
    end

    -- Ensure parent directory exists
    sys.call("mkdir -p /etc/tcp-relay-bridge")

    local f, err = io.open(CONFIG_PATH, "w")
    if not f then
        http.status(500, "Internal Server Error")
        http.write(json.stringify({error = "cannot write config: " .. tostring(err)}))
        return
    end

    -- Pretty-print with indent=2
    f:write(json.stringify(cfg, true))
    f:close()

    http.write('{"ok":true}')
end

-- ── API: GET /api/get_status ──────────────────────────────────────────────

function api_get_status()
    http.prepare_content("application/json")

    -- Read daemon-written status file
    local f = io.open(STATUS_PATH, "r")
    if f then
        local data = f:read("*a")
        f:close()
        if data and #data > 0 then
            http.write(data)
            return
        end
    end

    -- Daemon not running or file missing
    http.write('{"clients":0,"bridges":0,"uptime_seconds":0,"channels":[],"client_list":[],"running":false}')
end

-- ── API: POST /api/restart ────────────────────────────────────────────────

function api_restart()
    http.prepare_content("application/json")
    local ret = sys.call("/etc/init.d/tcp-relay-bridge restart 2>/dev/null")
    if ret == 0 then
        http.write('{"ok":true}')
    else
        http.status(500, "Internal Server Error")
        http.write('{"error":"restart failed","code":' .. tostring(ret) .. '}')
    end
end

-- ── API: POST /api/start ──────────────────────────────────────────────────

function api_start()
    http.prepare_content("application/json")
    local ret = sys.call("/etc/init.d/tcp-relay-bridge start 2>/dev/null")
    http.write(ret == 0 and '{"ok":true}' or '{"error":"start failed"}')
end

-- ── API: POST /api/stop ───────────────────────────────────────────────────

function api_stop()
    http.prepare_content("application/json")
    local ret = sys.call("/etc/init.d/tcp-relay-bridge stop 2>/dev/null")
    http.write(ret == 0 and '{"ok":true}' or '{"error":"stop failed"}')
end
