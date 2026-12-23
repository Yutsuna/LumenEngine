--[[
-- @file Maths.lua
-- @brief Lumen.Maths namespace and native binding of Lumen::Maths. This file is LSP metadata only; the functions run in C++.
--]]

---@meta
-- Lumen.Maths: native binding of Lumen::Maths. This file is LSP metadata only; the functions run in C++.

---@class LumenMaths
---@field Vec2 fun(X: number, Y: number): number[]
---@field Vec3 fun(X: number, Y: number, Z: number): LumenVec3
---@field Vec4 fun(X: number, Y: number, Z: number, W: number): number[]
---@field Add fun(Left: LumenVec3, Right: LumenVec3): LumenVec3
---@field Sub fun(Left: LumenVec3, Right: LumenVec3): LumenVec3
---@field ScaleVector fun(Vector: LumenVec3, Factor: number): LumenVec3
---@field Length fun(Vector: LumenVec3): number
---@field LengthSquared fun(Vector: LumenVec3): number
---@field Normalize fun(Vector: LumenVec3): LumenVec3
---@field IsFinite fun(Vector: LumenVec3): boolean
---@field Identity fun(): LumenMat4
---@field Translate fun(Translation: LumenVec3): LumenMat4
---@field Scale fun(Scale: LumenVec3): LumenMat4
---@field Multiply fun(Left: LumenMat4, Right: LumenMat4): LumenMat4
---@field RotateX fun(AngleRadians: number): LumenMat4
---@field RotateY fun(AngleRadians: number): LumenMat4
---@field RotateZ fun(AngleRadians: number): LumenMat4
---@field Perspective fun(FieldOfViewRadians: number, AspectRatio: number, NearPlane: number, FarPlane: number): LumenMat4
---@field Orthographic fun(Width: number, Height: number, NearPlane: number, FarPlane: number): LumenMat4
---@field LookAt fun(Eye: LumenVec3, Target: LumenVec3, Up: LumenVec3): LumenMat4
---@field TransformPoint fun(Matrix: LumenMat4, Point: LumenVec3): LumenVec3
---@field TransformDirection fun(Matrix: LumenMat4, Direction: LumenVec3): LumenVec3
---@field TransformNormal fun(Matrix: LumenMat4, Normal: LumenVec3): LumenVec3
---@field Determinant3 fun(Matrix: LumenMat4): number
---@field Clamp fun(Value: number, Min: number, Max: number): number
---@field Min fun(A: number, B: number): number
---@field Max fun(A: number, B: number): number
---@field Abs fun(Value: number): number
---@field Floor fun(Value: number): number
---@field Ceil fun(Value: number): number
---@field Sqrt fun(Value: number): number
---@field Sin fun(Value: number): number
---@field Cos fun(Value: number): number
---@field Tan fun(Value: number): number
---@field Atan2 fun(Y: number, X: number): number
---@field Exp fun(Value: number): number
---@field WrapAngle fun(Value: number): number
---@field Pi number
---@field TwoPi number
---@field HalfPi number
---@field DegToRad number
---@field RadToDeg number

local Maths = {}

---@param Left LumenVec3
---@param Right LumenVec3
---@return number
function Maths.Dot( Left, Right ) end

---@param Left LumenVec3
---@param Right LumenVec3
---@return LumenVec3
function Maths.Cross( Left, Right ) end

---@param Vector LumenVec3
---@param Fallback LumenVec3
---@return LumenVec3
function Maths.NormalizeOr( Vector, Fallback ) end

---@param A number
---@param B number
---@return boolean
function Maths.IsEqual( A, B ) end

Lumen.Maths = Maths
