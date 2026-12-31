# Download BeamNG.drive with Steam on a Mac

**Steam for Mac can download the Windows game files** through its built-in
console, even if your Library shows no Install button. You don’t need a
Windows PC.

Sign in to Steam for Mac with an account that owns
[BeamNG.drive](https://store.steampowered.com/app/284160/). Allow about
20 GiB for the download and 56 GiB of free disk space for the game.

1. With Steam running, paste `steam://nav/console` into Safari’s address
   bar and allow it to open Steam. You can also run this in Terminal.

   ```sh
   open 'steam://nav/console'
   ```

2. In the **Console** tab in Steam, paste the following command and press Return.

   ```text
   download_depot 284160 284161 3929003974364820703
   ```

   Keep the last number. It selects the [Windows depot manifest](https://steamdb.info/depot/284161/manifests/)
   for the [December 15 release of Alpha v0.41](https://steamdb.info/patchnotes/27318751/).
   Leaving it off downloads the latest build, which may be incompatible.

3. **Wait for “Depot download complete” in Steam’s Console.** This first
   message means the download has started.

   ```text
   Downloading depot 284161 (16833 files, 20169 MB) ...
   ```

   Leave Steam running. The console may stay quiet for the entire download,
   even after the game folder appears. Continue when you see this message
   with the matching manifest number. The path below is shortened.

   ```text
   Depot download complete : "...\steamapps\content\app_284160\depot_284161" (manifest 3929003974364820703)
   ```

4. Open **BeamNG.app**. If it finds the downloaded game automatically,
   you’re done. Otherwise, follow the steps below to select the folder manually.

   For a standard Steam installation on Mac, copy this path.

   ```text
   ~/Library/Application Support/Steam/Steam.AppBundle/Steam/Contents/MacOS/steamapps/content/app_284160/depot_284161/
   ```

   If Steam prints a different path, remove the surrounding quotes and
   replace every backslash (`\`) with a forward slash (`/`) before pasting it.

   In the folder picker, press
   **Shift–Command–G**, paste the path and press Return. Select
   **depot_284161** and click **Use This Folder**.

Keep that folder in place. BeamNG.app reads the files there every time you play.
Hold **Option** while opening the app to choose another folder.

## If you can’t find the folder

Try this alternate path with **Shift–Command–G** in Finder or the folder picker.

```text
~/Library/Application Support/Steam/steamapps/content/app_284160/depot_284161/
```

The folder you choose should contain `content` and `BinArm64` side by side.
Check that `BinArm64` contains both `BeamNG.drive.arm64.exe` and
`libbeamng.arm64.dll`. You can leave the folder named `depot_284161`.

If Steam can’t download that manifest, you can also copy the entire
`steamapps/common/BeamNG.drive` folder from a Windows PC with Alpha v0.41
installed. Choose the copied folder in BeamNG.app.
