# Proffieboard for Arduino IDE

Use this package to upload ProffieOS to a V1, V2 or V3 lightsaber board.
[Recent changes](CHANGELOG.md) · [Uploader options](#uploader-options)

## 🚀 Upload to your saber

Before you start, check which board version you have and use a USB cable that supports data.
[First-time setup and USB drivers](https://pod.hubbe.net/proffieboard-setup.html) · [Install this fork](TECHNICAL.md#using-this-fork)

1. Open `ProffieOS.ino` in Arduino IDE. Check that the selected configuration is for your saber.
2. Connect your board. Under **Tools → Board**, select your Proffieboard version.
3. Under **Tools → Port**, choose the port that appeared when you plugged in the board.
4. On Windows with V3, choose **Tools → Uploader → Proffie Fast**. For other boards or operating systems, keep the defaults.
5. Click **Upload** (→). Wait for Arduino to confirm success and the board to reconnect before unplugging it.

## Uploader options

On **Windows with Proffieboard V3**, open **Tools → Uploader**.

| Option | When to use it |
| --- | --- |
| **Proffie Fast** | Start here. This is the fastest option and the V3 default. |
| **Proffie Default** | Try this if Fast stalls or fails. It gives the board more time between steps. |
| **Original dfu-util 0.9** | Switch back to the original uploader if you still have trouble. |

## 🔧 If you get stuck

- **No port appears?** Try another USB data cable and check the [USB drivers](https://pod.hubbe.net/proffieboard-setup.html).
- **Missing Uploader on Windows V3?** Click **Tools → Reload Board Data** and select V3 from this fork again.

[Technical guide for developers](TECHNICAL.md)
