--[[
-- @file Runtime.lua
-- @brief Runtime namespace and loop settings and frame statistics.
--]]

---@meta
-- Loop settings and frame statistics.

---@class LumenLoopSettings
---@field MaxFrameRate? number
---@field MaxFrameTime? number

---@class LumenRuntimeStats
---@field FrameCount? number
---@field FrameMilliseconds? number
---@field AverageFrameMilliseconds? number
---@field bHasRenderer? boolean
---@field Renderer? table

local Ns = {}

---@param Request? LumenEmptyQuery
---@return LumenLoopSettings
function Ns.GetLoopSettings( Request ) end

---@param Request? LumenLoopSettings
---@return LumenLoopSettings
function Ns.SetLoopSettings( Request ) end

---@param Request? LumenEmptyQuery
---@return LumenRuntimeStats
function Ns.GetStatistics( Request ) end

Lumen.Runtime = Ns
