# Changes since v1.0.50

Not released yet. Collect everything here, then use it for the release notes.

## App
- Put the normal icon back after the holidays (the logo wears a Santa hat for now): `git checkout 4064797 -- resources/icon.png resources/icon.ico`. The build doesn't notice a new .ico by itself: delete `build/src/CMakeFiles/chatterino-lib.dir/__/autogen/windows.rc.res` before building so Solrino.exe gets the new icon.
- New: Setting to hide the End poll button on the poll banner (Show the End poll button).

## Mac (not ready to announce)

- Mac app is named Solrino with its own icon and app ID, so it doesn't share settings with Moltorino.
- On Mac, Solrino doesn't try to run the Windows installer for updates; it tells people to get new versions from the website.
- `.github/workflows/solrino-mac.yml` builds a test `Solrino.dmg` on GitHub's Mac machines, only when started by hand. Not run yet: it needs the code on GitHub first.
- Windows-only parts (Now Playing, the installer) don't work on Mac yet.

## Website

- **Mac downloads, hidden until the Mac release:** set `MAC_READY = true` in `site/nav.js` and change "Free for Windows" in `site/_build.py` to turn them on. separate downloads for Windows and Mac. Mac visitors get "Download for Mac" with Mac install steps; everyone sees a "Get the Mac/Windows version" link under the main button; the line under it says "Free for Windows and Mac". These are in `site/nav.js` and `site/_build.py` locally, so any website deploy before the Mac release would put them live. Deploy the badge server's `?platform=mac` download first, and attach `Solrino.dmg` to the GitHub release.
