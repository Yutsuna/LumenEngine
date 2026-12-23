--[[
-- @file Scripting.lua
-- @brief Scripting namespace and REPL evaluation, file execution, completion, prompt and script language inspection.
--]]

---@meta
-- REPL evaluation, file execution, completion, prompt and script language inspection.

---@class LumenScriptError
---@field Code? string
---@field Message? string

---@class LumenScriptExecuteRequest
---@field Mod? string
---@field Source? string
---@field ChunkName? string
---@field bAsExpression? boolean

---@class LumenScriptExecuteReply
---@field Values? table

---@class LumenScriptRunFileRequest
---@field Mod? string
---@field File? string

---@class LumenScriptPrompt
---@field Text? string

---@class LumenScriptLanguageInfo
---@field Name? string
---@field Extensions? string[]

---@class LumenScriptLanguageList
---@field Languages? LumenScriptLanguageInfo[]

---@class LumenModFailure
---@field Name? string
---@field Error? LumenScriptError

local Ns = {}

---@param Request? LumenScriptExecuteRequest
---@return LumenScriptExecuteReply
function Ns.Execute( Request ) end

---@param Request? LumenScriptRunFileRequest
---@return LumenScriptExecuteReply
function Ns.RunFile( Request ) end

---@param Text string # Lua source prefix to complete
---@return string[]
function Ns.Complete( Text ) end

---@param Request? LumenEmptyQuery
---@return LumenScriptPrompt
function Ns.GetPrompt( Request ) end

---@param Request? LumenEmptyQuery
---@return LumenScriptLanguageList
function Ns.ListLanguages( Request ) end

---@param Request? LumenOwnerRelease
---@return nil
function Ns.UnregisterOwner( Request ) end

---@param Callback fun(Payload: LumenModFailure)
---@return LumenSubscription
function Ns.ModFailed:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenAttachedMod)
---@return LumenSubscription
function Ns.AttachedModChanged:Subscribe( Callback ) end

Lumen.Scripting = Ns
