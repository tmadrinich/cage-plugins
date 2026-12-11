# Installing The Cage plugins (Mac)

1. Download the latest build: repo → **Actions** → newest green run → **The-Cage-Plugins-macOS** (or a zip from **Releases**). Unzip it.
2. Copy the files:
   - `Components/*.component` → `~/Library/Audio/Plug-Ins/Components/` (Logic)
   - `VST3/*.vst3` → `~/Library/Audio/Plug-Ins/VST3/` (other DAWs)
   In Finder: Go → Go to Folder… and paste the path.
3. Clear the download quarantine (Terminal, once per new build):
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/Cage*.component
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Cage*.vst3
   ```
4. Restart Logic. If it doesn't show up: Logic → Settings → Plug-in Manager → select **The Cage** → Reset & Rescan Selection.

The plugins appear under **Audio FX → The Cage**.
