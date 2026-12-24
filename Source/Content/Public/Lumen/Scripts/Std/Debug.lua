--[[
-- @file Debug.lua
-- @brief Debug namespace: what the engine measures of itself, and the level a debug view displays.
--]]

---@meta
-- What the engine measures of itself, and the level a debug view displays.
-- A value with no source is nil, never a false 0. Averages cover the last DebugConfig.SamplePeriod (0.25 s)
-- and are nil until a first one is over.

-- What keeps images from coming faster: the longest work when it fills the time of an image, else the frame cap.
---@alias LumenDebugBottleneck "Unknown"|"FrameCap"|"MainThread"|"RenderThread"|"Gpu"

---@class LumenDebugFrameStats
---@field Width? number
---@field Height? number
---@field Technique? LumenRenderTechnique
---@field FrameRate? number # Presented images per second
---@field FrameMilliseconds? number # Between two images; grows while none arrives
---@field WorstFrameMilliseconds? number # The longest of them
---@field TickRate? number # Engine loop ticks per second
---@field TickMilliseconds? number
---@field WorstTickMilliseconds? number

---@class LumenDebugLoadStats
---@field MainThreadMilliseconds? number # One tick, without the wait of the frame limiter
---@field RenderThreadMilliseconds? number # One image, without the waits for the GPU and the screen
---@field GpuMilliseconds? number # One image; nil on a GPU without timestamps
---@field CpuPercent? number # This process, 100 being every logical core
---@field GpuPercent? number # This renderer: GpuMilliseconds in FrameMilliseconds
---@field Bottleneck LumenDebugBottleneck

---@class LumenDebugMemoryStats
---@field ProcessBytes? number # Physical memory of this process
---@field SystemTotalBytes? number # Physical memory of the machine
---@field VideoBytes? number # Buffers and textures of the renderer on the GPU
---@field VideoTotalBytes? number # Memory of the GPU; nil when its driver does not tell

---@class LumenDebugContentStats
---@field Worlds? number
---@field Actors? number # Every actor of the open worlds
---@field Entities? number # Actors with a position
---@field Meshes? number # Meshes attached to an actor
---@field DrawCalls? number # Per image
---@field Proxies? number # Meshes the renderer knows
---@field Services? number # Topic prefixes: "World", "Renderer"...
---@field Topics? number
---@field Modules? number

---@class LumenDebugHealthStats
---@field DroppedCommands? number # Commands nobody received
---@field RejectedProxies? number # Meshes missing from the last image
---@field RejectedRenderCommands? number # Refused by a full render queue, in this session
---@field DroppedSnapshots? number # Never drawn: normal when the loop outruns the screen

---@class LumenDebugStats
---@field Frame LumenDebugFrameStats
---@field Load LumenDebugLoadStats
---@field Memory LumenDebugMemoryStats
---@field Content LumenDebugContentStats
---@field Health LumenDebugHealthStats

---@class LumenDebugStatsFilter
---@field Names? string[] # "Frame.FrameRate", "Memory.*"; everything by default

-- Each level keeps the lines of the previous ones: 1 is it smooth, 2 what limits it, 3 what fills up,
-- 4 what the engine holds and loses.
---@class LumenDebugDisplay
---@field Level? number # 0 hides the display, up to 4
---@field Names? string[] # Statistics to add to the level: "Frame.WorstTickMilliseconds", "Load.*"

local Ns = {}

---@param Request? LumenEmptyQuery
---@return LumenDebugStats
function Ns.GetStats( Request ) end

---@param Name string # "Frame.FrameRate", or a section such as "Frame"
---@return any # nil when it has no value now; an unknown name is an error
function Ns.GetStat( Name ) end

---@param Request? LumenDebugStatsFilter
---@return table<string, any> # From "Memory.ProcessBytes" to its value
function Ns.FindStats( Request ) end

---@param Request? LumenDebugDisplay
---@return LumenDebugDisplay # What is applied
function Ns.DisplayInfo( Request ) end

---@param Callback fun(Payload: LumenDebugStats)
---@return LumenSubscription
function Ns.Sampled:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenDebugDisplay)
---@return LumenSubscription
function Ns.DisplayChanged:Subscribe( Callback ) end

Lumen.Debug = Ns
