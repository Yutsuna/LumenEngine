--[[
-- @file Maths.lua
-- @brief Lumen standard Maths standard library.
]]

local Maths = {}

function Maths.Vec3 (X, Y, Z)
    return { X or 0.0, Y or 0.0, Z or 0.0 }
end

function Maths.Add (Left, Right)
    return { Left[1] + Right[1], Left[2] + Right[2], Left[3] + Right[3] }
end

function Maths.Sub (Left, Right)
    return { Left[1] - Right[1], Left[2] - Right[2], Left[3] - Right[3] }
end

function Maths.Scale (Vector, Factor)
    return { Vector[1] * Factor, Vector[2] * Factor, Vector[3] * Factor }
end

function Maths.Dot (Left, Right)
    return Left[1] * Right[1] + Left[2] * Right[2] + Left[3] * Right[3]
end

function Maths.Cross (Left, Right)
    return {
        Left[2] * Right[3] - Left[3] * Right[2],
        Left[3] * Right[1] - Left[1] * Right[3],
        Left[1] * Right[2] - Left[2] * Right[1],
    }
end

function Maths.Length (Vector)
    return math.sqrt(Maths.Dot(Vector, Vector))
end

function Maths.Normalize (Vector)
    local VectorLength = Maths.Length(Vector)
    if VectorLength == 0.0 then
        return { 0.0, 0.0, 0.0 }
    end
    return Maths.Scale(Vector, 1.0 / VectorLength)
end

function Maths.Lerp (From, To, Alpha)
    return From + (To - From) * Alpha
end

function Maths.Clamp (Value, Minimum, Maximum)
    return math.max(Minimum, math.min(Maximum, Value))
end

function Maths.Identity ()
    return { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } }
end

function Maths.Translate (X, Y, Z)
    return { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { X, Y, Z, 1 } }
end

function Maths.ScaleMatrix (X, Y, Z)
    return { { X, 0, 0, 0 }, { 0, Y, 0, 0 }, { 0, 0, Z, 0 }, { 0, 0, 0, 1 } }
end

function Maths.Multiply (Left, Right)
    local Result = {}
    for Column = 1, 4 do
        Result[Column] = {}
        for Row = 1, 4 do
            local Sum = 0.0
            for Inner = 1, 4 do
                Sum = Sum + Left[Inner][Row] * Right[Column][Inner]
            end
            Result[Column][Row] = Sum
        end
    end
    return Result
end

return Maths
