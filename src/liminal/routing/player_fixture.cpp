// Compile the staging probe in its original v1 configuration, as a separate unit.
// It snaps C sharp to C. Return only the tone due now, without exporting a v1 ABI.
#include <probepads/player.cpp>
extern "C" bool selected_player(unsigned root, unsigned velocity,
                                unsigned& pitch, unsigned& strength) {
    probepads::State state{};
    opxy::player::Controls controls{};
    opxy::player::Plan plan{};
    if (!probepads::press(state,controls,root,velocity,plan) || plan.count!=1 ||
        plan.tones[0].delay || !state.held) return false;
    pitch=plan.tones[0].pitch;
    strength=plan.tones[0].velocity;
    probepads::release(state,root);
    return state.held==0;
}
