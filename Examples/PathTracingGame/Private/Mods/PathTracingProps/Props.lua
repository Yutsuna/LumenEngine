--[[
-- @file Props.lua
-- @brief Declares the props to spawn in the scene.
--]]

local function Sphere(Diameter)
	return { Shape = "Sphere", Size = { Diameter, Diameter, Diameter } }
end

return {
	{
		--[[
        -- Ground diffuse
        --]]
		Name = "Ground",
		Primitive = { Shape = "Plane", Size = { 40.0, 0.0, 40.0 } },
		Surface = { BaseColor = { 0.55, 0.55, 0.55 }, Roughness = 0.9 },
		Position = { 0.0, 0.0, 0.0 },
	},
	{
		--[[
        -- Gold smooth conductor
        --]]
		Name = "Gold",
		Primitive = Sphere(1.0),
		Surface = { BaseColor = { 1.0, 0.78, 0.34 }, Metallic = 1.0, Roughness = 0.15 },
		Position = { -3.0, 0.5, 0.0 },
	},
	{
		--[[
        -- Glass refraction and caustics
        --]]
		Name = "Glass",
		Primitive = Sphere(1.0),
		Surface = { BaseColor = { 1.0, 1.0, 1.0 }, Roughness = 0.0, Transmission = 1.0, IOR = 1.5 },
		Position = { -1.8, 0.5, 0.0 },
	},
	{
		--[[
        -- Plastic diffuse base, clearcoat reflection
        --]]
		Name = "Plastic",
		Primitive = Sphere(1.0),
		Surface = { BaseColor = { 0.8, 0.05, 0.05 }, Roughness = 0.35, Clearcoat = 1.0 },
		Position = { -0.6, 0.5, 0.0 },
	},
	{
		--[[
        -- Copper rough conductor
        --]]
		Name = "Copper",
		Primitive = { Shape = "Cylinder", Size = { 1.0, 1.0, 1.0 } },
		Surface = { BaseColor = { 0.95, 0.64, 0.54 }, Metallic = 1.0, Roughness = 0.35 },
		Position = { 0.6, 0.5, 0.0 },
	},
	{
		--[[
        -- Mirror perfect specular
        --]]
		Name = "Mirror",
		Primitive = { Shape = "Box", Size = { 1.0, 1.0, 1.0 } },
		Surface = { BaseColor = { 0.95, 0.95, 0.95 }, Metallic = 1.0, Roughness = 0.0 },
		Position = { 1.8, 0.5, 0.0 },
	},
	{
		--[[
        -- Emitter sampled as an area light by the integrator
        --]]
		Name = "Emitter",
		Primitive = Sphere(0.5),
		Surface = { BaseColor = { 1.0, 1.0, 1.0 }, Emission = { 1.0, 0.55, 0.2 }, EmissionStrength = 12.0 },
		Position = { 3.0, 0.25, 0.0 },
	},
}
