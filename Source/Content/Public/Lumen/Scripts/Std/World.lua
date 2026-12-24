--[[
-- @file World.lua
-- @brief World namespace and the LumenWorld / LumenActor objects scripts receive.
--]]

---@meta
-- World namespaces and the LumenWorld / LumenActor objects scripts receive.

---@alias LumenTickFailurePolicy "RequestExit"|"Continue"
---@alias LumenActorRole "Standalone"|"Authority"|"Replica"

---@class LumenWorldDesc
---@field WorkerCount? number
---@field MaxFixedStepsPerTick? number
---@field MaxActors? number
---@field DeferredCommandCapacity? number
---@field ActorOutboxCapacity? number
---@field EmissionCapacity? number
---@field HierarchyCapacity? number
---@field FixedDeltaTime? number
---@field WorldId? number
---@field Rendering? table
---@field TickFailurePolicy? LumenTickFailurePolicy
---@field ReplicationConfig? table
---@field ReplicationRole? LumenActorRole
---@field PartitionConfig? table

---@class LumenWorldShare
---@field Name? string
---@field World? LumenWorld

---@class LumenWorldQuery
---@field Name? string

---@class LumenWorldStatistics # Totals over the open worlds
---@field WorldCount number
---@field ActorCount number # Every actor
---@field EntityCount number # Actors with a position
---@field MeshCount number # Meshes attached to an actor

---@class LumenActor
local LumenActor = {}

---@param Message string
---@param Payload? table
---@return nil
function LumenActor:Post( Message, Payload ) end

---@return boolean
function LumenActor:IsValid() end

---@return number
function LumenActor:GetId() end

---@return number
function LumenActor:GetWorldId() end

---@class LumenWorld
local LumenWorld = {}

---@param Type string # Registered actor type name, e.g. "StaticActor"
---@param Options? table # Optional transform, mesh and arguments table
---@return LumenActor
function LumenWorld:Spawn( Type, Options ) end

---@param Actor LumenActor
---@return nil
function LumenWorld:DestroyActor( Actor ) end

---@param Actor LumenActor
---@param Attachment table
---@return nil
function LumenWorld:AttachMesh( Actor, Attachment ) end

---@param Actor LumenActor
---@return nil
function LumenWorld:DetachMesh( Actor ) end

---@return boolean
function LumenWorld:IsValid() end

---@return number
function LumenWorld:GetWorldId() end

---@return nil
function LumenWorld:Close() end

local Ns = {}

---@param Request? LumenWorldDesc
---@return LumenWorld
function Ns.Create( Request ) end

---@param Request? LumenWorldShare
---@return nil
function Ns.Share( Request ) end

---@param Request? LumenWorldQuery
---@return LumenWorld
function Ns.Find( Request ) end

---@param Request? LumenEmptyQuery
---@return LumenWorldStatistics
function Ns.GetStatistics( Request ) end

---@param Request? LumenOwnerRelease
---@return nil
function Ns.UnregisterOwner( Request ) end

---@param Callback fun(Payload: string) # Failure code of EWorldTickError
---@return LumenSubscription
function Ns.TickFailed:Subscribe( Callback ) end

Lumen.World = Ns
