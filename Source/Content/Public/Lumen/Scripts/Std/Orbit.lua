--[[
-- @file Orbit.lua
-- @brief Orbit namespace and orbit camera controllers.
--]]

---@meta
-- Orbit camera controllers.

---@class LumenOrbitCreateRequest
---@field World? LumenWorld
---@field InitialState? table
---@field FieldOfViewDegrees? number
---@field NearPlane? number
---@field FarPlane? number

---@class LumenOrbitResetRequest
---@field Target? LumenOrbit|number

---@class LumenOrbit
local LumenOrbit = {}

---@return boolean
function LumenOrbit:IsValid() end

---@return number
function LumenOrbit:GetId() end

---@return nil
function LumenOrbit:Reset() end

local Ns = {}

---@param Request? LumenOrbitCreateRequest
---@return LumenOrbit
function Ns.Create( Request ) end

---@param Request? LumenOrbitResetRequest
---@return nil
function Ns.Reset( Request ) end

Lumen.Orbit = Ns
