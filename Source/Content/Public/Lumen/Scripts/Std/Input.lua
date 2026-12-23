--[[
-- @file Input.lua
-- @brief Input namespace and input bindings, capture, key/button/mouse/focus events.
--]]

---@meta
-- Input bindings, capture, key/button/mouse/focus events.

---@class LumenInputAxisRequest
---@field Name? string
---@field Left? LumenKey[]
---@field Right? LumenKey[]
---@field Up? LumenKey[]
---@field Down? LumenKey[]

---@class LumenInputButtonRequest
---@field Name? string
---@field Keys? LumenKey[]

---@class LumenInputKeyEvent
---@field Key? LumenKey
---@field PhysicalKey? LumenKey
---@field Modifiers? string
---@field bIsRepeated? boolean

---@class LumenInputTextEvent
---@field CodePoint? number

---@class LumenInputButtonEvent
---@field Button? string

---@class LumenInputMouseMoveEvent
---@field X? number
---@field Y? number
---@field DeltaX? number
---@field DeltaY? number

---@class LumenInputMouseWheelEvent
---@field Delta? number

---@class LumenInputFocusEvent
---@field bFocused? boolean

---@class LumenInputCaptureEvent
---@field Owner? string
---@field bCaptured? boolean

local Ns = {}

---@param Request? LumenEmptyQuery
---@return nil
function Ns.Capture( Request ) end

---@param Request? LumenInputAxisRequest
---@return nil
function Ns.RegisterAxis( Request ) end

---@param Request? LumenInputButtonRequest
---@return nil
function Ns.RegisterButton( Request ) end

---@param Request? LumenOwnerRelease
---@return nil
function Ns.UnregisterOwner( Request ) end

---@param Request? LumenOwnerRelease
---@return nil
function Ns.ReleaseCapture( Request ) end

---@param Callback fun(Payload: LumenInputKeyEvent)
---@return LumenSubscription
function Ns.KeyDown:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputKeyEvent)
---@return LumenSubscription
function Ns.KeyUp:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputTextEvent)
---@return LumenSubscription
function Ns.Text:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputButtonEvent)
---@return LumenSubscription
function Ns.MouseDown:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputButtonEvent)
---@return LumenSubscription
function Ns.MouseUp:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputButtonEvent)
---@return LumenSubscription
function Ns.MouseDoubleClick:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputMouseMoveEvent)
---@return LumenSubscription
function Ns.MouseMove:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputMouseWheelEvent)
---@return LumenSubscription
function Ns.MouseWheel:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputFocusEvent)
---@return LumenSubscription
function Ns.FocusChanged:Subscribe( Callback ) end

---@param Callback fun(Payload: LumenInputCaptureEvent)
---@return LumenSubscription
function Ns.CaptureChanged:Subscribe( Callback ) end

Lumen.Input = Ns
