# moonlight-common-c for Starkade

The source code of moonlight-common-c as used in [Starkade](https://starkade.app), an app for iPhone, iPad and Apple TV. It is
published here to meet the project's license. For moonlight-common-c itself, go to the upstream project.

## Upstream

- moonlight-common-c: https://github.com/moonlight-stream/moonlight-common-c at ff760406382ab819c1d371e954ac6a3de4f9984a

## Changes

The first commit is the upstream source, unmodified. Later commits contain Starkade's changes, made in 2026, along with
the scripts that build it. System ROM files that upstream includes but the build does not use are left out.

## Building

On a Mac with Xcode and XcodeGen:

    cd Cores/src/Moonlight && xcodegen && xcodebuild -target Moonlight_iOS

For Apple TV the target is `Moonlight_tvOS`.

## License

See `LICENSE.txt`. Starkade's changes are released under the same license as the code they modify. The software comes
without warranty. Starkade is not affiliated with the upstream project or with any console maker.

Questions about this copy: support@starkade.app
