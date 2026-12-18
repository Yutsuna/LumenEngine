-- Lumen standard library: Maths.
-- Pure Lua vector and matrix helpers shared by every mod; no engine call is made here.
-- Vectors are arrays { X, Y, Z }; matrices are column-major arrays of 16 numbers.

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
    return { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }
end

function Maths.Translate (X, Y, Z)
    local Matrix = Maths.Identity()
    Matrix[13], Matrix[14], Matrix[15] = X, Y, Z
    return Matrix
end

function Maths.ScaleMatrix (X, Y, Z)
    local Matrix = Maths.Identity()
    Matrix[1], Matrix[6], Matrix[11] = X, Y, Z
    return Matrix
end

function Maths.Multiply (Left, Right)
    local Result = {}
    for Column = 0, 3 do
        for Row = 0, 3 do
            local Sum = 0.0
            for Inner = 0, 3 do
                Sum = Sum + Left[Inner * 4 + Row + 1] * Right[Column * 4 + Inner + 1]
            end
            Result[Column * 4 + Row + 1] = Sum
        end
    end
    return Result
end

return Maths
