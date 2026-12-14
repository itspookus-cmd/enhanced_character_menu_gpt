#pragma once

namespace ECM::Settings
{
	inline constexpr std::size_t BOX_COUNT = 12;

	// how much of the screen's height the body may fill, as FLICK's framing halfHeight. below the top the whole body still fits
	inline constexpr float ZOOM_MIN  = 0.30f;
	inline constexpr float ZOOM_MAX  = 0.98f;
	inline constexpr float ZOOM_STEP = 0.04f;

	// the layout is in a 1280x720 stage's units, scaled with the screen's height and measured from the screen's centre,
	// so it stays round the character on any screen shape
	inline constexpr float STAGE_HEIGHT = 720.0f;

	struct Values
	{
		bool enabled          = true;
		bool openOnCharacter  = true;  // the inventory opens on the character screen rather than the item list

		// camera
		bool  centreCamera = true;   // take over Show Player In Inventory's camera to frame the body dead centre
		float zoom         = 0.82f;  // FLICK framing halfHeight: bigger is closer
		float cameraX      = 0.0f;   // framing centre, -1 to 1 across the screen
		float cameraY      = 0.0f;   // framing centre, -1 to 1 up the screen
		bool  wheelZoom    = true;   // the mouse wheel zooms while the character screen shows

		// boxes
		float boxSize      = 74.0f;
		float boxGap       = 9.0f;
		float leftColumnX  = -380.0f;
		float rightColumnX = 380.0f;
		float columnY      = 9.0f;  // positive is down, as on the stage. between the page's header and footer
		float boxOpacity   = 0.55f;
		bool  showLabels   = true;
		bool  showCounts   = true;   // the small squares beside each box, one per other item for that slot

		// hover grid
		int   gridColumns   = 4;
		int   gridRows      = 4;      // rows shown before it scrolls
		float gridCellScale = 0.72f;   // a grid cell's size against a box's

		// item pictures, from the icon pack
		bool showIcons = true;

		int version = 0;
	};

	inline Values values;

	// each box's own nudge from its column spot, in stage units
	inline std::array<ImVec2, BOX_COUNT> boxOffsets{};

	// switches between the character screen and the item list. G by default
	inline FUCK::ManagedHotkey toggleKey;

	void Load();
	void Save();
	void SaveKeys();
	void ResetLayout();
	void ResetCamera();

	[[nodiscard]] FUCK::ManagedHotkey DefaultToggleKey();
}
