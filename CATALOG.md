# Catalog preparation for SDK 2

The [catalog rules](https://github.com/etcetc000/open-xy/blob/e0a8538f386a5bcb6ecff92a0722e5bdf773e329/docs/catalog.md#submit-a-machine) assign permanent IDs. The [local extension rules](https://github.com/etcetc000/open-xy/blob/e0a8538f386a5bcb6ecff92a0722e5bdf773e329/docs/extensions.md#local-platform-extensions) require replacing local adapters with adopted SDK capabilities before a release can be pinned.

| Tool | Proposed catalog action |
|---|---|
| Morph | Reuse [morphcapture](https://github.com/etcetc000/open-xy/blob/e0a8538f386a5bcb6ecff92a0722e5bdf773e329/catalog/machines/morphcapture.json), already reserved as a controller. Measure the final revision on hardware. |
| Print Player | Reuse [print_player](https://github.com/etcetc000/open-xy/blob/e0a8538f386a5bcb6ecff92a0722e5bdf773e329/catalog/extensions/print_player.json), already reserved as an extension. |
| Hocket | [Reserve hocket_router](https://github.com/etcetc000/open-xy/compare/staging...erhenius:open-xy:catalog/reserve-hocket-router) for post-player routing. Preserve the existing [hocket player ID](https://github.com/etcetc000/open-xy/blob/e0a8538f386a5bcb6ecff92a0722e5bdf773e329/catalog/machines/hocket.json) and its projects. |
| Mic Triggers | [Reserve mic_triggers](https://github.com/etcetc000/open-xy/compare/staging...erhenius:open-xy:catalog/reserve-mic-triggers) as an extension. |
| Shared services | Keep implementation details out of the list of user-selectable tools. Agree on the public platform API with maintainers through [#928](https://github.com/etcetc000/open-xy/issues/928). |

## Review order

[Display PR #637](https://github.com/etcetc000/open-xy/pull/637) covers the registered AUX display offer. It does not provide instrument input ownership, guarded edits, note delivery, mic input or print permissions. Evaluate [#1036](https://github.com/etcetc000/open-xy/pull/1036) for isolated player access and checked writes. Test [#886](https://github.com/etcetc000/open-xy/pull/886) against sustained input before retiring the corresponding local code. Neither is assumed in this pin.

Build each client with only its declared SDK services and no prototype files. Test stock and loaded pages, note release and pattern writes. Tag the exact revisions tested. Before switching Morph to draft or published, supply a hardware profiling record for that commit. Extensions have separate [entry requirements](https://github.com/etcetc000/open-xy/blob/e0a8538f386a5bcb6ecff92a0722e5bdf773e329/docs/extensions.md) and do not use the machine CPU field.

## Ready-to-review reservation text

### Reserve hocket_router for Hocket on the instrument panel

Reserve the extension ID for post-player Note, Arp and Spray. This version leaves the track player available. The existing hocket player ID and saved selections stay unchanged. This change adds one reservation, with no executable pin, platform code or build changes.

### Reserve mic_triggers for microphone-driven notes

Reserve the extension ID for Hum and Hit, with active-track or explicitly selected destinations. This change adds one reservation, with no executable pin, platform code or build changes.

Both branches target staging because they use the SDK 2 per-entry layout. Each passed `python3.12 -B sdk.py catalog check --base e0a8538f386a5bcb6ecff92a0722e5bdf773e329` separately. No catalog release is claimed by a reservation.
