--[[
-- @file _Lumen.lua
-- @brief Shared types and the root of Lumen's script API. Declaration only: never executed by a mod.
--]]

---@meta
-- Shared types and the root of Lumen's script API. Declaration only: never executed by a mod.

---@alias LumenVec3 number[] # 3 numbers { X, Y, Z }
---@alias LumenMat4 number[][] # Column-major 4x4 matrix (4 columns of 4 numbers)
---@alias LumenKey string # Key name: "A".."Z", "Spacebar", "Escape", "F1"...
---@alias LumenModState "Unloaded"|"Loading"|"Loaded"|"Failed"

---@class LumenEmptyQuery # Payload of calls that take no field
local LumenEmptyQuery = {}

---@class LumenOwnerRelease
---@field Owner? string
local LumenOwnerRelease = {}

---@class LumenSubscription
local LumenSubscription = {}

---@return nil
function LumenSubscription:Unsubscribe() end

---@return boolean
function LumenSubscription:IsActive() end

Lumen = {}

---@param Namespace? string # Namespace to list; empty lists everything this context may call
---@return string[]
function Lumen.List( Namespace ) end

---@param Name string # Qualified name such as "World.Find"
---@return table # Schema of the payload accepted by the topic
function Lumen.Describe( Name ) end
