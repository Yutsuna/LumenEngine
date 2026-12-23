--[[
-- @file Console.lua
-- @brief Register Scene commands to the console API.
--]]

local Console = {}

function Console.Install(Scene)
	Props = Scene.Props
	function RespawnProp(Key)
		Scene:Respawn(Key)
	end
	function RespawnAll()
		Scene:RespawnAll()
	end
	function ClearProps()
		Scene:Clear()
	end
	function AddProp(Prop)
		return Scene:Add(Prop)
	end
	function RemoveProp(Key)
		Scene:Remove(Key)
	end
end

return Console
