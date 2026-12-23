--[[
-- @file Environment.lua
-- @brief Environment namespace and sky, sun, time-of-day and environment drive controls.
--]]

---@meta
-- Sky, sun, time-of-day and environment drive controls.

---@class LumenEnvironmentCreateRequest
---@field World? LumenWorld
---@field Sky? table
---@field Sun? table
---@field Time? table
---@field Clouds? table

---@class LumenEnvironmentDriveRequest
---@field Target? LumenEnvironment|number
---@field TimeRateHoursPerSecond? number
---@field CloudRatePerSecond? number

---@class LumenEnvironmentTargetRequest
---@field Target? LumenEnvironment|number

---@class LumenEnvironmentRenderState
---@field WorldId? number
---@field State? table

---@class LumenEnvironment
local LumenEnvironment = {}

---@return boolean
function LumenEnvironment:IsValid() end

---@return number
function LumenEnvironment:GetId() end

---@return nil
function LumenEnvironment:Reset() end

local Ns = {}

---@param Request? LumenEnvironmentCreateRequest
---@return LumenEnvironment
function Ns.Create( Request ) end

---@param Request? LumenEnvironmentDriveRequest
---@return nil
function Ns.Drive( Request ) end

---@param Request? LumenEnvironmentTargetRequest
---@return nil
function Ns.Reset( Request ) end

---@param Callback fun(Payload: LumenEnvironmentRenderState)
---@return LumenSubscription
function Ns.RenderStateChanged:Subscribe( Callback ) end

Lumen.Environment = Ns
