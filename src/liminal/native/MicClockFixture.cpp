// The SDK's hardware transport driver requires Blackfin. Link the host ABI only.
// mic_check.cpp separately exercises the real SDK packet codec and both exchanges.
extern "C" unsigned liminal_panel_ms() { return 0; }
extern "C" void liminal_mic_panel_update() {}
