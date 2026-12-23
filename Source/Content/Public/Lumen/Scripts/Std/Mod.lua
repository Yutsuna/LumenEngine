--[[
-- @file Mod.lua
-- @brief Mod namespace and mod lifecycle, discovery, attachment and session grants.
--]]

---@meta
-- Mod lifecycle, discovery, attachment and session grants.

---@class LumenModInfo
---@field Name? string
---@field Version? string
---@field Language? string
---@field Directory? string
---@field State? LumenModState
---@field Problem? string
---@field Permissions? string[]

---@class LumenModIssue
---@field Directory? string
---@field Message? string

---@class LumenModList
---@field Mods? LumenModInfo[]
---@field Issues? LumenModIssue[]

---@class LumenModOperation
---@field Names? string[]

---@class LumenModDirectory
---@field Path? string

---@class LumenAttachedMod
---@field Name? string
---@field Language? string

---@class LumenModNameRequest
---@field Name? string

---@class LumenModNewRequest
---@field Name? string
---@field Language? string

---@class LumenModGrantRequest
---@field Name? string
---@field Pattern? string

local Ns = {}

---@param Request? LumenEmptyQuery
---@return LumenModList
function Ns.List( Request ) end

---@param Request? LumenModNewRequest
---@return LumenModOperation
function Ns.New( Request ) end

---@param Request? LumenModNameRequest
---@return LumenModOperation
function Ns.Load( Request ) end

---@param Request? LumenModNameRequest
---@return LumenModOperation
function Ns.Unload( Request ) end

---@param Request? LumenModNameRequest
---@return LumenModOperation
function Ns.Reload( Request ) end

---@param Request? LumenModNameRequest
---@return LumenModDirectory
function Ns.GetDirectory( Request ) end

---@param Request? LumenModNameRequest
---@return LumenAttachedMod
function Ns.Attach( Request ) end

---@param Request? LumenEmptyQuery
---@return LumenAttachedMod
function Ns.Detach( Request ) end

---@param Request? LumenModGrantRequest
---@return nil
function Ns.Grant( Request ) end

Lumen.Mod = Ns
