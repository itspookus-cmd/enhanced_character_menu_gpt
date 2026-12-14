#include "CameraOverride.h"

#include "Page.h"
#include "Settings.h"

namespace ECM
{
	namespace
	{
		// how long to wait for Show Player In Inventory's camera after the inventory opens, in frames
		constexpr std::uint32_t MAX_WAIT_FRAMES = 240;

		using Flags = FUCK::CameraSessionFlags;

		FUCK::CameraScreenRect Framing()
		{
			const auto& v = Settings::values;
			FUCK::CameraScreenRect rect;
			rect.centreX    = v.cameraX;
			rect.centreY    = v.cameraY;
			rect.halfHeight = std::clamp(v.zoom, Settings::ZOOM_MIN, Settings::ZOOM_MAX);
			return rect;
		}
	}

	const char* CameraOverride::StateName(State a_state)
	{
		switch (a_state) {
		case State::kOff:       return "Off";
		case State::kWaiting:   return "Waiting for Show Player In Inventory's camera";
		case State::kActive:    return "Active";
		case State::kSkipped:   return "Skipped";
		case State::kTakenOver: return "Taken over by another camera";
		default:                return "?";
		}
	}

	void CameraOverride::SetState(State a_state, const char* a_reason)
	{
		const State old = state.exchange(a_state);
		reason          = a_reason;
		if (old != a_state) {
			if (a_reason && *a_reason) {
				logger::info("[Camera] {} -> {} ({})", StateName(old), StateName(a_state), a_reason);
			} else {
				logger::info("[Camera] {} -> {}", StateName(old), StateName(a_state));
			}
		}
	}

	void CameraOverride::Tick(bool a_wanted, float a_interval)
	{
		const State current = state.load();

		if (!a_wanted) {
			if (current == State::kActive) {
				End();
			} else if (current == State::kWaiting) {
				SetState(State::kOff);
			}
			return;
		}

		switch (current) {
		case State::kOff:
			waitFrames = 0;
			SetState(State::kWaiting);
			[[fallthrough]];
		case State::kWaiting:
			if (TryBegin()) {
				break;
			}
			if (state.load() == State::kWaiting && ++waitFrames > MAX_WAIT_FRAMES) {
				SetState(State::kSkipped, "Show Player In Inventory's camera never started. Is it installed and enabled for the inventory?");
			}
			return;
		case State::kActive:
			break;
		default:
			// skipped or taken over: leave the camera alone until the inventory closes
			return;
		}

		if (framingDirty.exchange(false)) {
			ApplyFraming();
		}
		FUCK::UpdateCamera(this, a_interval);
	}

	bool CameraOverride::TryBegin()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || !player->Get3D()) {
			return false;
		}

		// our session continues SPII's, which has to be running and showing the player
		if (!FUCK::IsCameraSubject(player)) {
			return false;
		}

		// SPII uses a different camera base for these, and frames them its own way
		if (player->IsOnMount()) {
			SetState(State::kSkipped, "riding");
			return false;
		}
		if (const auto* actorState = player->AsActorState(); actorState && actorState->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) {
			SetState(State::kSkipped, "sitting or lying down");
			return false;
		}

		FUCK::CameraSessionOptions options;
		options.client      = this;
		options.context     = "CharacterScreen";
		options.base        = FUCK::CameraBase::kThirdPerson;
		options.subject     = nullptr;  // the player
		options.flags       = Flags::kContinueView | Flags::kNoKeyboard | Flags::kRunPhysics | Flags::kRunEffects |
		                      Flags::kHoldHeadStill | Flags::kFollowPose;
		options.startFramed = true;
		options.framingRect = Framing();

		if (!FUCK::BeginCameraSession(options)) {
			SetState(State::kSkipped, "FLICK refused to start the camera session");
			return false;
		}

		paused = false;
		SetState(State::kActive);
		ApplyFraming();
		framingDirty = false;
		return true;
	}

	void CameraOverride::ApplyFraming()
	{
		// kContinueView carries on SPII's flags, including upper-body framing if its user turned that on. we always want the whole body
		FUCK::SetCameraUpperBody(this, false);
		const auto rect = Framing();
		FUCK::SetCameraBodyFraming(this, true, rect, 0.0f);
		logger::info("[Camera] framing centre ({:.2f}, {:.2f}) halfHeight {:.2f}", rect.centreX, rect.centreY, rect.halfHeight);
	}

	void CameraOverride::End()
	{
		if (state.load() == State::kActive) {
			FUCK::EndCameraSession(this);
		}
		if (state.load() != State::kOff) {
			SetState(State::kOff);
		}
	}

	void CameraOverride::Reset()
	{
		End();
		waitFrames   = 0;
		framingDirty = false;
		paused       = false;
	}

	void CameraOverride::OnCameraUpdate(FUCK::CameraControlState& a_state, float)
	{
		// FLICK's camera leaves the mouse alone while it's over one of our boxes
		a_state.mouseLocked = Page::IsOpen();  // the page has the mouse while it shows
	}

	bool CameraOverride::IsCameraScrollBlocked()
	{
		// the wheel is ours while it zooms the framing
		return Settings::values.wheelZoom;
	}

	void CameraOverride::OnCameraTakenOver()
	{
		state  = State::kTakenOver;
		reason = "another plugin began a camera session";
		logger::info("[Camera] another plugin's camera took over");
	}

	void CameraOverride::OnCameraPaused()
	{
		paused = true;
		logger::info("[Camera] paused under another plugin's camera");
	}

	void CameraOverride::OnCameraResumed()
	{
		paused = false;
		logger::info("[Camera] resumed");
	}
}
