#pragma once

#include <imgui.h>

namespace Keys {

	int ToVirtualKey(ImGuiKey key); // 0 when there is no mapping

	bool IsGameFocused();

	bool IsChordDown(ImGuiKeyChord chord);

	class Edge {
	public:
		bool Pressed(ImGuiKeyChord chord);

	private:
		bool was_down = true; // so a key held at startup doesn't fire
		ImGuiKeyChord last_chord = 0;
	};

	// Render thread. RDR2's raw input can stop window messages, so key state is polled.
	void FeedImGui();

	void Shutdown();

}
