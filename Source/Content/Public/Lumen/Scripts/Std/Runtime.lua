--[[
-- @file Runtime.lua
-- @brief Runtime namespace and loop settings. Statistics are in Debug.lua.
--]]

---@meta
-- Loop settings. Statistics are in Debug.lua.

---@class LumenLoopSettings
---@field MaxFrameRate? number
---@field MaxFrameTime? number

local Ns = {}

---@param Request? LumenEmptyQuery
---@return LumenLoopSettings
function Ns.GetLoopSettings( Request ) end

---@param Request? LumenLoopSettings
---@return LumenLoopSettings
function Ns.SetLoopSettings( Request ) end

Lumen.Runtime = Ns
