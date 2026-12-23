--[[
-- @file Scene.lua
-- @brief Guest scene managing prop actors in the shared world.
--]]

local Scene = {}
Scene.__index = Scene

local function FindIndex(Props, Key)
	if type(Key) == "number" then
		if Props[Key] ~= nil then
			return Key
		end
		return nil
	end
	for Index, Prop in ipairs(Props) do
		if Prop.Name == Key then
			return Index
		end
	end
	return nil
end

local function SpawnOne(SceneInstance, Index)
	local Prop = SceneInstance.Props[Index]
	local Size = Prop.Primitive.Size
	local GeometryKey = Prop.Primitive.Shape .. ":" .. table.concat(Size, ",")

	local Geometry = SceneInstance.Geometries[GeometryKey]
	if Geometry == nil then
		Geometry = Lumen.Renderer.CreatePrimitive(Prop.Primitive)
		SceneInstance.Geometries[GeometryKey] = Geometry
	end

	local Material = Lumen.Renderer.CreateMaterial({ Surface = Prop.Surface })
	local Position = Prop.Position
	SceneInstance.Materials[Index] = Material

	return SceneInstance.World:Spawn("StaticActor", {
		Transform = Lumen.Maths.Translate(Position),
		Mesh = { Geometry = Geometry, Material = Material },
	})
end

function Scene.New(World, Props)
	return setmetatable({
		World = World,
		Props = Props,
		Spawned = {},
		Materials = {},
		Geometries = {},
	}, Scene)
end

function Scene:Respawn(Key)
	local Index = FindIndex(self.Props, Key)
	if Index == nil then
		error("Respawn: no prop matching '" .. tostring(Key) .. "'")
	end
	if self.Spawned[Index] ~= nil then
		self.World:DestroyActor(self.Spawned[Index])
	end
	self.Materials[Index] = nil
	self.Spawned[Index] = SpawnOne(self, Index)
end

function Scene:Clear()
	for Index, Actor in pairs(self.Spawned) do
		self.World:DestroyActor(Actor)
		self.Spawned[Index] = nil
	end
	self.Materials = {}
end

function Scene:RespawnAll()
	self:Clear()
	for Index = 1, #self.Props do
		self.Spawned[Index] = SpawnOne(self, Index)
	end
end

function Scene:Add(Prop)
	if Prop == nil then
		error("Add: a prop table is required")
	end
	table.insert(self.Props, Prop)
	local Index = #self.Props
	self.Spawned[Index] = SpawnOne(self, Index)
	return Index
end

function Scene:Remove(Key)
	local Index = FindIndex(self.Props, Key)
	if Index == nil then
		error("Remove: no prop matching '" .. tostring(Key) .. "'")
	end
	table.remove(self.Props, Index)
	self:RespawnAll()
end

return Scene
