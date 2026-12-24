--[[
-- @file Renderer.lua
-- @brief Renderer namespace and renderer sessions, geometry, materials, techniques and frame events.
--]]

---@meta
-- Renderer sessions, geometry, materials, techniques and frame events.

---@alias LumenPrimitiveShape "Plane"|"Box"|"Sphere"|"Cylinder"
---@alias LumenRenderCullMode "None"|"Front"|"Back"
---@alias LumenRenderTechnique "Raster"|"PathTracing"
---@alias LumenRenderTechniqueMask "None"|"Raster"|"PathTracing"
---@alias LumenRenderAssetKind "Geometry"|"Material"|"Technique"|"PostFeature"
---@alias LumenRenderFrameResult "Idle"|"Enqueued"|"Completed"|"Dropped"|"QueueFull"|"CapacityExceeded"|"InvalidState"|"DeviceLost"|"DeviceClosed"|"RHIError"|"GraphError"|"Presented"|"SwapchainOutOfDate"|"SwapchainSuboptimal"|"ReadbackReady"|"Shutdown"

---@class LumenOpenSessionRequest
---@field World? LumenWorld
---@field Feature? any
---@field Technique? LumenRenderTechnique
---@field PathTracing? table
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
---@field PathTracing? table

---@class LumenRenderFrameCompleted
---@field Result? LumenRenderFrameResult
---@field Technique? LumenRenderTechnique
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
---@field PathTracing? table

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
---@return table
function Ns.GetTechnique( Request ) end

---@param Request? LumenSetTechniqueRequest
---@return table
function Ns.SetTechnique( Request ) end

---@param Callback fun(Payload: LumenRenderFrameCompleted)
---@return LumenSubscription
function Ns.FrameCompleted:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenRenderAssetFailed)
---@return LumenSubscription
function Ns.AssetFailed:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenTechniqueChanged)
---@return LumenSubscription
function Ns.TechniqueChanged:Subscribe( Callback ) end

Lumen.Renderer = Ns
