# moonlight-common-c (vendored)

The GameStream/Moonlight protocol core behind PC streaming (App/Stream/GameStream/GameStreamSession.swift): RTSP
setup, the ENet control stream, video depacketizing with Reed-Solomon FEC, audio FEC, stream encryption and input.

- moonlight-common-c, https://github.com/moonlight-stream/moonlight-common-c at ff760406382ab819c1d371e954ac6a3de4f9984a (GPL-3.0, LICENSE.txt)
- enet (Moonlight's fork), https://github.com/cgutman/enet at dc2b340ad5014bdda041b331a118410569475e04 (MIT, enet/LICENSE)
- nanors, https://github.com/sleepybishop/nanors at a9b1636f9c98dbfdd0daeaf6982ccd24d1c30f29 (MIT, nanors/LICENSE)

Copied as is. Left out: enet's Windows file and nanors' unused 16-bit codecs. To update, copy the same files from a
newer checkout (moonlight-common-c with `--recurse-submodules`) and note the new commits here.
