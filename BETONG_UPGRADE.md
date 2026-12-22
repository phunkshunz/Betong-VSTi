# BETONG 1.12 / BETONG XL test candidate

FREE retains all old factory samples, pad/track dimensions, presets and identity. New sessions use antialiased pitch-up interpolation, anti-aliased nonlinear glue/rumble/master shaping and a unity dry master path; legacy session state explicitly selects legacy algorithms. User/imported sample paths are never silently replaced. The test branch implements the sequencer-first B layout with right-side library and actual waveforms. Portable banks package original audio and full state, excluding credentials.

XL has an independent product identity and 32 pads, 16 tracks, 128 step pages, 8 scenes, four sample layers, velocity ranges, round robin and a mixer with per-pad routes. Direct output 1–16 is stereo, post pad and associated lane filter/drive/crush/pan/volume, pre global master and shared sends. Disabled host buses return to master; direct audio is never simultaneously summed into master. Hosts may enable buses differently. Unassigned pads have pad shaping without lane processing.

XL uses owner-provided one-way salted licence digests, no plaintext included; the dedicated native test executable has a test-only entitlement seam. The current public test branch does not publish release assets. All formats require native gate evidence before packaging.
