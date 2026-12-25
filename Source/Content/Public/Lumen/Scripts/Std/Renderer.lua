--[[
-- @file Renderer.lua
-- @brief Renderer namespace and renderer sessions, geometry, materials, techniques and frame events.
--]]

---@meta
-- Renderer sessions, geometry, materials, techniques and frame events.

---@alias LumenPrimitiveShape "Plane"|"Box"|"Sphere"|"Cylinder"
---@alias LumenRenderCullMode "None"|"Front"|"Back"
---@alias LumenRenderTechnique "Raster"|"PathTracing"
---@alias LumenRenderTechniqueMask "None"|"Raster"|"PathTracing"|"Raster|PathTracing"
---@alias LumenRenderAssetKind "Geometry"|"Material"|"Technique"|"PostFeature"|"Settings"
---@alias LumenAntiAliasingMethod "None"|"FXAA"|"MSAA"|"TAA"
---@alias LumenRenderFrameResult "Idle"|"Enqueued"|"Completed"|"Dropped"|"QueueFull"|"CapacityExceeded"|"InvalidState"|"DeviceLost"|"DeviceClosed"|"RHIError"|"GraphError"|"Presented"|"SwapchainOutOfDate"|"SwapchainSuboptimal"|"ReadbackReady"|"Shutdown"

---@class LumenOpenSessionRequest
---@field World? LumenWorld
---@field Feature? any
---@field Technique? LumenRenderTechnique
---@field Settings? LumenRenderSettings # Whole: a setting left out takes its default. Without it, the configured ones
---@field AllowedTechniques? LumenRenderTechniqueMask

---@class LumenCreateGeometryRequest
---@field Positions? LumenVec3[]
---@field Colors? LumenVec3[]
---@field Normals? LumenVec3[]
---@field Indices? number[]

---@class LumenCreatePrimitiveRequest
---@field Shape? LumenPrimitiveShape
---@field Size? LumenVec3

---@class LumenCreateMaterialRequest
---@field Shader? string
---@field Surface? table
---@field Cull? LumenRenderCullMode

---@class LumenResizeRequest
---@field Width? number
---@field Height? number
---@field Depth? number

---@class LumenSetTechniqueRequest
---@field Technique? LumenRenderTechnique

---@class LumenImageSettings
---@field RenderScale? number # Internal resolution relative to the output, above 0 and up to 1. Default 1
---@field Exposure? number # Linear exposure before tone mapping, above 0. Default 1
---@field bAutoExposure? boolean # Exposure follows the light of the environment, times Exposure. Default false

---@class LumenFxaaSettings
---@field EdgeThreshold? number # Smallest contrast that counts as an edge, 0.03 to 0.5. Default 0.125
---@field Subpixel? number # How much details thinner than a pixel are softened, 0 to 1. Default 0.75

---@class LumenTaaSettings
---@field JitterSamples? number # Distinct positions sampled inside a pixel, 2 to 32. Default 8
---@field Blend? number # Weight of the new image, above 0 and up to 1. Default 0.1
---@field ClampSigma? number # Deviations from its neighbours a past colour may keep, 0.5 to 4. Default 1.25
---@field CutDistance? number # Metres the camera moves in one image to restart the history, > 0. Default 2
---@field CutAngle? number # Degrees the camera turns in one image to restart the history, (0, 180]. Default 30

-- Smooths the edges. FXAA filters the image of either technique; MSAA and TAA belong to the raster technique, the path
-- tracer smooths its edges by accumulating. A method the technique cannot apply is kept for when it can.
---@class LumenAntiAliasingSettings
---@field Method? LumenAntiAliasingMethod # Default "MSAA"
---@field Samples? number # Coverage samples of MSAA: 2, 4, 8 or 16, up to the GPU limit. Default 4
---@field Fxaa? LumenFxaaSettings
---@field Taa? LumenTaaSettings

-- Sun shadows of the raster technique; the path tracer draws its own from its rays. Every visible mesh casts one,
-- glass included.
---@class LumenShadowSettings
---@field bEnabled? boolean # Default true
---@field Resolution? number # Side of one cascade in texels, a power of two from 256 to 8192. Default 2048
---@field Cascades? number # Shadow maps the distance is split into, 1 to 4. Default 4
---@field Distance? number # Metres from the camera past which nothing is shadowed, above 0. Default 100
---@field FilterRadius? number # Softness of the edges in texels, 0 to 4. Default 1.5
---@field CloudHistory? number # Images the shadow of the clouds takes to follow the light, 1 to 64; 1 follows at once. Default 32

---@class LumenPathTracingHistorySettings
---@field CameraLimit? number # Samples a pixel keeps while the camera moves, 1 to 1024. Default 32
---@field LightingLimit? number # Samples a pixel keeps while the light changes, 1 to 1024. Default 8

---@class LumenPathTracingDenoiseSettings
---@field PassCount? number # Wide passes, 2 or 4: they blend up to 4 or 16 pixels away. Default 4
---@field LuminanceSigma? number # Difference of light still blended, in deviations of the noise, above 0. Default 4

---@class LumenPathTracingLightSettings
---@field SunShare? number # Share of the shadow rays sent to the sun rather than to emitters, 0.01 to 0.99. Default 0.5
---@field Candidates? number # Emitter points compared before the first shadow ray of a path, 1 to 32. Default 4

---@class LumenPathTracingSettings
---@field MaxBounces? number # Surfaces a path may meet, 1 to 32. Default 8
---@field TargetSamples? number # Samples per pixel after which tracing stops, 0 = never. Default 2048
---@field RussianRouletteDepth? number # Bounces before a path may end early at random, 0 to 32. Default 3
---@field MaxRadiance? number # Brightest indirect light one sample may bring, above 0. Default 32
---@field RayEpsilon? number # Metres a ray starts away from the surface it leaves, above 0 and up to 0.1. Default 0.0001
---@field Regularization? number # Least roughness of what a path meets after a rough surface, 0 to 1. Default 0.1
---@field bAccumulate? boolean # false = one sample per frame, no averaging. Default true
---@field bDenoise? boolean # Default true
---@field bInterleave? boolean # One pixel of every 2x2 block per frame; false = every pixel. Default true
---@field History? LumenPathTracingHistorySettings
---@field Denoise? LumenPathTracingDenoiseSettings
---@field Light? LumenPathTracingLightSettings

---@class LumenRenderSettings
---@field Image? LumenImageSettings # Both techniques
---@field AntiAliasing? LumenAntiAliasingSettings # Raster; FXAA also filters path tracing
---@field Shadows? LumenShadowSettings # Raster
---@field PathTracing? LumenPathTracingSettings # Path tracing

-- What GetSettings returns. ActiveAntiAliasing is what the last image was drawn with, "None" before the first one.
-- It is reported, not set: SetSettings accepts and ignores it, so the whole table can be given back.
---@class LumenRenderSettingsState : LumenRenderSettings
---@field ActiveAntiAliasing? LumenAntiAliasingMethod

---@class LumenRenderFrameCompleted
---@field Result? LumenRenderFrameResult
---@field Technique? LumenRenderTechnique
---@field ActiveAntiAliasing? LumenAntiAliasingMethod
---@field LastRequestedFrame? number
---@field LastConsumedFrame? number
---@field LastConsumedSequence? number
---@field LastSubmittedTimeline? number
---@field LastCompletedTimeline? number
---@field DroppedSnapshotCount? number
---@field RejectedCommandCount? number
---@field PresentCount? number
---@field DrawCallCount? number
---@field ProxyCount? number
---@field SnapshotMeshCount? number
---@field RejectedProxyCount? number
---@field bHasActiveCamera? boolean
---@field bHasForwardPass? boolean
---@field bHasCustomFeature? boolean
---@field ReadbackByteCount? number
---@field ExtensionFrameCount? number
---@field RenderedFrameCount? number # Frames submitted to the GPU
---@field RenderBusyNanoseconds? number # Of the render thread on these frames, without its waits
---@field GpuTimedFrameCount? number # Frames whose GPU time was read; stays 0 on a GPU without timestamps
---@field GpuBusyNanoseconds? number # Of the GPU on these frames
---@field LastPresentIntervalNanoseconds? number # Between the last two presented images
---@field PreviousPresentIntervalNanoseconds? number # The one before
---@field VideoMemoryBytes? number # Buffers and textures this renderer holds on the GPU
---@field VideoMemoryTotalBytes? number # Memory of the GPU, 0 when its driver does not tell
---@field Extent? table

---@class LumenRenderAssetFailed
---@field Kind? LumenRenderAssetKind
---@field Id? number
---@field Message? string

---@class LumenTechniqueChanged
---@field bSessionOpen? boolean
---@field Technique? LumenRenderTechnique
---@field bAllowsRaster? boolean
---@field bAllowsPathTracing? boolean

---@class LumenRenderSession
local LumenRenderSession = {}

---@return boolean
function LumenRenderSession:IsActive() end

---@return nil
function LumenRenderSession:Reset() end

---@class LumenGeometry
local LumenGeometry = {}

---@return boolean
function LumenGeometry:IsValid() end

---@return number
function LumenGeometry:GetId() end

---@return nil
function LumenGeometry:Reset() end

---@class LumenMaterial
local LumenMaterial = {}

---@return boolean
function LumenMaterial:IsValid() end

---@return number
function LumenMaterial:GetId() end

---@return nil
function LumenMaterial:Reset() end

local Ns = {}

---@param Request? LumenOpenSessionRequest
---@return LumenRenderSession
function Ns.OpenSession( Request ) end

---@param Request? LumenCreateGeometryRequest
---@return LumenGeometry
function Ns.CreateGeometry( Request ) end

---@param Request? LumenCreatePrimitiveRequest
---@return LumenGeometry
function Ns.CreatePrimitive( Request ) end

---@param Request? LumenCreateMaterialRequest
---@return LumenMaterial
function Ns.CreateMaterial( Request ) end

---@param Request? LumenResizeRequest
---@return nil
function Ns.Resize( Request ) end

---@param Request? LumenEmptyQuery
---@return LumenTechniqueChanged
function Ns.GetTechnique( Request ) end

---@param Request? LumenSetTechniqueRequest
---@return LumenTechniqueChanged
function Ns.SetTechnique( Request ) end

---@param Request? LumenEmptyQuery
---@return LumenRenderSettingsState # Of the open session, or the configured ones when none is open
function Ns.GetSettings( Request ) end

-- Changes only the settings it names: SetSettings { PathTracing = { MaxBounces = 4 } } keeps every other one.
-- A value out of its range, or a name that does not exist, is an error that says which, and changes nothing.
---@param Request? LumenRenderSettingsState # ActiveAntiAliasing is ignored
---@return LumenRenderSettings # Every setting, once changed
function Ns.SetSettings( Request ) end

---@param Callback fun(Payload: LumenRenderFrameCompleted)
---@return LumenSubscription
function Ns.FrameCompleted:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenRenderAssetFailed)
---@return LumenSubscription
function Ns.AssetFailed:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenTechniqueChanged)
---@return LumenSubscription
function Ns.TechniqueChanged:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenRenderSettings)
---@return LumenSubscription
function Ns.SettingsChanged:Subscribe( Callback ) end

Lumen.Renderer = Ns
