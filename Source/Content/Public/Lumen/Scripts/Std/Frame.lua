--[[
-- @file Frame.lua
-- @brief Frame namespace and engine frame lifecycle events.
--]]

---@meta
-- Engine frame lifecycle events.

---@class LumenFrameTick
---@field DeltaSeconds? number
---@field Alpha? number

local Ns = {}

---@param Callback fun(Payload: LumenFrameTick)
---@return LumenSubscription
function Ns.Input:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenFrameTick)
---@return LumenSubscription
function Ns.Update:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenFrameTick)
---@return LumenSubscription
function Ns.PreRender:Subscribe( Callback ) end

Lumen.Frame = Ns
