--[[
-- @file Shader.lua
-- @brief Shader namespace and shader set loading by name.
--]]

---@meta
-- Shader set loading by name.

local Ns = {}

---@param Name string # Qualified shader program name
---@return nil # Shader sets are native handles; use the material API
function Ns.Load( Name ) end

Lumen.Shader = Ns
