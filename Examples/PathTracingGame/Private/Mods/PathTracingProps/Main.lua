--[[
-- @file Main.lua
-- @brief Entry point for the LuminaProps mod.
--]]

local Scene = require("Scene")
local Props = require("Props")
local Console = require("Console")

local Instance

function OnLoad()
	local World = Lumen.World.Find({ Name = "Main" })
	Instance = Scene.New(World, Props)
	Instance:RespawnAll()
	Console.Install(Instance)
end

function OnUnload()
	Instance = nil
end
