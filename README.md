# ESP Intervalometer

An ESP32/ESP8266-based web app and server that runs sequences of camera actions, either over Wi-Fi using the Canon CCAPI or by infrared as a Canon remote.

## Index

- [Features](#features)
- [Screenshots](#screenshots)
- [Installation](#installation)
  - [Building and uploading](#building-and-uploading)
  - [Infrared trigger](#infrared-trigger)
  - [Canon camera compatibility](#canon-camera-compatibility)
  - [CCAPI activation](#ccapi-activation)
- [Usage](#usage)
  - [Connect phone or computer](#connect-phone-or-computer)
  - [Connect camera](#connect-camera)
  - [Join a Wi-Fi network](#join-a-wi-fi-network)
  - [Creating a sequence](#creating-a-sequence)
  - [Saving sequences](#saving-sequences)
  - [Starting at a certain time](#starting-at-a-certain-time)
  - [Example sequences](#example-sequences)
  - [Running a sequence](#running-a-sequence)
  - [Manual shutter control](#manual-shutter-control)
  - [Serial interface](#serial-interface)
- [Development](#development)
- [To-do](#to-do)

## Features

- Runs on both ESP32 and ESP8266
- Custom sequences that can trigger the shutter and change settings such as ISO, aperture, and shutter speed
- Nested loops, limited by duration and/or number of repetitions
- Bulb exposures of any length
- Infrared trigger for Canon cameras that support the RC-1 remote, including those without Wi-Fi
- Actions at a certain date and time, and schedules that repeat on certain days of the week
- Saved sequences that are stored on the board, as well as import and export as JSON files
- Summary of how long a sequence will take, how many shots it has, and when it will finish
- Can join your Wi-Fi network alongside its own, with an address like `http://esp-intervalometer.local`
- Sets the board's clock automatically, from the page or from the internet
- Remembers the last used sequence and camera IP address across restarts
- Serial interface for controlling the intervalometer, or for having it control other devices
- Realtime status updates across multiple devices using WebSockets
- Simple design for easy operation on mobile devices, made with Svelte
- Dark and light modes for use in both nighttime and harsh daylight
- Detailed error messages for easy diagnosis of issues

## Screenshots

[<img src="screenshots/screenshot_1.png" alt="Screenshot showing options to connect ESP and camera" width="200">](/screenshots/screenshot_1.png)
[<img src="screenshots/screenshot_2.png" alt="Screenshot showing sequence editor" width="200">](/screenshots/screenshot_2.png)
[<img src="screenshots/screenshot_3.png" alt="Screenshot showing sequence in progress" width="200">](/screenshots/screenshot_3.png)
[<img src="screenshots/screenshot_5.png" alt="Screenshot showing sequence summary and saved sequences" width="200">](/screenshots/screenshot_5.png)
[<img src="screenshots/screenshot_6.png" alt="Screenshot showing repeating schedules and Wi-Fi settings" width="200">](/screenshots/screenshot_6.png)
[<img src="screenshots/screenshot_4.png" alt="Screenshot showing example of error message" width="200">](/screenshots/screenshot_4.png)

## Installation

### Building and uploading

This project uses [PlatformIO](https://platformio.org/) for dependency management, building, and uploading.

1. Install PlatformIO in your IDE of choice.
2. Clone this repo and open the `intervalometer` folder, which is a PlatformIO project folder.
3. Plug in your board and run the upload command for its environment:

   | Board   | Environment | Default IR pin |
   | ------- | ----------- | -------------- |
   | ESP32   | `esp32`     | GPIO 25        |
   | ESP8266 | `esp8285`   | GPIO 13        |

   To use the command line instead, run `pio run -e esp32 -t upload` (or `-e esp8285`) in the `intervalometer` folder.

The project was tested using an ESP32 DevKit V1 and a generic ESP8266 dev board. Others that are supported by the Arduino core should work, but you may need to change `board` in `intervalometer/platformio.ini`.

### Infrared trigger

This is optional, and only needed for triggering the camera by infrared. It emulates the Canon RC-1 remote, so it should work with cameras that support that remote. It was tested with the EOS 10S.

The IR pin should control a 940 nm IR LED, which is on when the pin is high. An LED usually needs more current than a pin can safely provide, so use a transistor to switch it, along with a suitable resistor to limit the LED's current.

To use a different pin, change `IR_LED_PIN` for your board in `intervalometer/platformio.ini`.

If you only plan to use infrared, you can skip the rest of the installation as well as the [Connect camera](#connect-camera) section.

### Canon camera compatibility

To control the camera over Wi-Fi, this project uses Canon's Camera Control API (CCAPI). However, only certain cameras are supported and the CCAPI needs to be "activated" on a per-camera basis. It would be nice if cameras included CCAPI functionality by default, but unfortunately we have to jump through some hoops just to enable it.

Supported cameras as of 2024-01-15: PowerShot V10, EOS R100, EOS R8, EOS R50, EOS R6 Mark II, EOS R7, EOS R10, EOS R3, EOS M50 Mark II, EOS R5, EOS R6, EOS 850D, EOS-1D X Mark III, EOS M200, EOS 90D, EOS M6 Mark II, PowerShot G5 X Mark II, PowerShot G7 X Mark III, EOS 250D, EOS RP, PowerShot SX70 HS

See [this article](https://developers.canon-europe.com/s/article/Latest-CCAPI) for more details. Some cameras require firmware updates to use all features.

### CCAPI activation

_(Based on [this article](https://developercommunity.usa.canon.com/s/article/How-do-I-apply-for-a-development-tool-SDK-API-Etc))_

1. Register for an account on the [Canon Developer Community](https://developercommunity.usa.canon.com/s/) website.
2. Click on the `SDK | API | DOWNLOADS` button at the top left.
3. Click `EOS & POWERSHOT CAMERAS`.
4. Navigate to the `CCAPI ACTIVATION TOOL` tab. It may be hidden beneath the `MORE` tab on the right.
5. Fill out the access request form. Below you can see my answers for the form, but I don't think the accuracy of the information matters too much.
   > <details><summary>My answers for the CCAPI access request form</summary><img src="screenshots/ccapi_form.png" alt="My answers for CCAPI access request form" width="500"></details>
6. You may need to wait for the form to process and refresh the page.
7. Navigate back to the `CCAPI ACTIVATION TOOL` tab.
8. Download the right version for your operating system (unfortunately there doesn't seem to be a Linux version).
9. Download the `CCAPI Getting Started/Operations` PDF for detailed instructions on using the tool.
   - In short: extract the ZIP, plug in your camera, power it on, launch the tool, hit the button, and confirm the following dialogs.

## Usage

While powered, the ESP creates a Wi-Fi network with these defaults:

- SSID: `ESP32_AP_XXXXXX` or `ESP8266_AP_XXXXXX`, where `XXXXXX` is different for each board (it's the end of its MAC address)
- Password: `defgecd7`
- IP address of the board: `192.168.4.1`

The SSID and password can be changed in `intervalometer/src/network.cpp`.

### Connect phone or computer

1. Connect to the ESP's Wi-Fi network. Your device may warn you that there's no internet connection and ask if it should stay connected; if so just affirm the connection.
2. In the address bar of a browser, type `http://192.168.4.1`. You should see the ESP Intervalometer interface, which connects to the ESP automatically. This also sets the board's clock, which is lost whenever it loses power.

### Connect camera

_Note: These instructions are written for the Canon EOS M200, but other camera models may be different._

1. Navigate to the Wi-Fi settings screen. You should see an option called `Canon Control API` (click below to see what it looks like on my camera).
   > <details><summary>Pictures showing navigation to Wi-Fi settings menu on Canon M200</summary><img src="screenshots/m200_menu.png" alt="Wireless tab in menu" width="348"> <img src="screenshots/m200_wifi.png" alt="Wi-Fi settings" width="348"></details>
   - If you don't see the `Canon Control API` option, make sure your camera is [compatible](https://developers.canon-europe.com/s/article/Latest-CCAPI) and you have followed the [CCAPI activation](#ccapi-activation) instructions above.
2. Select `Camera Control API`, select `Add connection`, then select `Add with wizard`.
3. If the ESP is powered, its network (see [above](#usage)) should show up on the list. Select it, and then enter and confirm the password (`defgecd7` by default).
   > <details><summary>Pictures showing network selection and password screens</summary><img src="screenshots/m200_network.png" alt="ESP network in wizard" width="348"> <img src="screenshots/m200_password.png" alt="Password screen" width="348"></details>
4. On the next screen, choose either automatic or manual IP. Setting a manual IP address is recommended so that it always stays the same. Specifically, `192.168.4.7` is the most convenient, since that value is the default value that is pre-populated on the website.
   > <details><summary>Pictures showing manual IP address setting</summary><img src="screenshots/m200_ip.png" alt="Setting 192.168.4.7 IP address" width="348"> <img src="screenshots/m200_ip2.png" alt="Setting 192.168.4.7 IP address" width="348"></details>
5. If all goes well, you should see a screen that says `Waiting to connect`, with the URL of the CCAPI endpoint.
6. Locate the `Connect camera` section of the ESP Intervalometer interface on your other connected device (see [above](#connect-phone-or-computer)). Enter the IP address shown on the camera. For example, if the camera shows `http://192.168.4.7:8080/ccapi`, only enter `192.168.4.7`. Then, press the `Connect` button.
7. The camera should briefly show a screen that says `Settings complete`, then give the option to disconnect, which means the connection has been saved.
8. In the future, you can connect to the network by selecting `Connect` in the main `Camera Control API` screen and selecting the network name.

### Join a Wi-Fi network

The ESP can also join an existing 2.4 GHz network, so that you can open the page without switching networks. Its own network stays available.

1. In the `Wi-Fi network` section, press `Search for networks` and choose yours (or type its name).
2. Enter the password and press `Join network`. The page may disconnect for a few seconds, since the ESP might have to switch channels.
3. From that network, open `http://esp-intervalometer.local` or the IP address that's shown. If another board already uses that name, part of its MAC address is added.

Some things to note:

- There is no login, so anyone on that network can open the page and control the camera.
- The password is stored unencrypted on the board. Use `Forget` to remove it.
- While connected to the internet, the ESP gets the time from `pool.ntp.org` or `time.nist.gov`.
- If the network isn't available, the ESP only looks for it for 20 seconds, then every 5 minutes while no sequence is running. This is because searching interrupts its own network, which the camera may be using.
- Networks that use 192.168.4.x addresses won't work, since the ESP's own network uses those.

### Creating a sequence

A sequence is a list of actions that run in order. Use the `Sequence` section to add, remove, and reorder them.

| Action                                                                                           | Description                                                                                    |
| ------------------------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------- |
| `Trigger shutter`                                                                                | Takes a photo over Wi-Fi                                                                       |
| `Control shutter`                                                                                | Presses (`full_press`) or releases (`release`) the shutter over Wi-Fi, e.g. for bulb exposures |
| `Set ISO`, `Set aperture`, `Set shutter speed`, `Set exposure compensation`, `Set shooting mode` | Changes a camera setting over Wi-Fi. The available values depend on the camera and lens.       |
| `Canon IR Trigger`                                                                               | Triggers the camera by infrared, either immediately or with the camera's 2 second delay        |
| `Loop`, `End loop`                                                                               | Repeats the actions in between                                                                 |
| `Dark frame cover`, `Device power`                                                               | Sends a message to another device (see [Serial interface](#serial-interface))                  |

Each action has a time, which is measured in one of these ways:

- `from start`: Since the start of the current loop cycle, or of the whole sequence if it isn't in a loop
- `after previous`: Since the previous action
- `at date/time`: At a specific date and time (see [Starting at a certain time](#starting-at-a-certain-time))

Times and durations are entered in seconds. Press the arrows next to the field to use days, hours, and minutes instead.

A loop stops once it reaches its duration or number of repetitions, whichever comes first. A value of 0 means no limit, so a loop with both set to 0 repeats until you stop it. The duration is only checked at the end of each cycle, so the last cycle is never cut short. Loops can be placed inside of other loops.

### Saving sequences

Use the `Saved sequences` section to save the current sequence on the ESP under a name, or to load and delete saved ones. They're kept in the board's flash, so there's no need for an SD card, and they stay there when restarting the board or uploading new firmware. Avoid saving while a sequence is running, since it can delay an action by up to about a second. The ESP8266 has less memory, so keep sequences to around 40 actions or fewer (loops help with this).

The last sequence that was started is also remembered, and will be shown after the board restarts. It won't start again by itself, unless it was still waiting for its start time.

To back up a sequence or move it to another board, use `Export JSON` and `Import JSON` in the `Sequence` section.

### Starting at a certain time

To wait for a date and time, set the `Offset` of an action to `at date/time`. If it's the first action, the whole sequence starts then, so any `from start` times count from that moment. Actions whose date and time already passed run right away.

To repeat a saved sequence, such as every night, use the `Schedules` section to choose the sequence, time, and days of the week. The time is in the time zone of the device that last opened the page, including changes for daylight saving time.

Some things to note:

- The ESP needs to know the time, which it forgets when it loses power. Open the page to set it, or [join a Wi-Fi network](#join-a-wi-fi-network) with internet access to set it automatically.
- If power is lost while waiting for a start time, the ESP continues waiting once it knows the time again. If the start time passed while it was off, the sequence won't run.
- Schedules that are missed are not run late. They're also skipped if another sequence is running, including one that's waiting for its start time.

### Example sequences

Take 100 photos, one every 10 seconds. The time of `End loop` sets the interval:

| Action            | Time | Offset       | Options          |
| ----------------- | ---- | ------------ | ---------------- |
| `Loop`            | 0    | `from start` | Repetitions: 100 |
| `Trigger shutter` | 0    | `from start` |                  |
| `End loop`        | 10   | `from start` |                  |

Take 60 second bulb exposures until stopped, with 10 seconds in between. Set the camera to bulb mode first:

| Action            | Time | Offset           | Options              |
| ----------------- | ---- | ---------------- | -------------------- |
| `Loop`            | 0    | `from start`     |                      |
| `Control shutter` | 0    | `from start`     | Action: `full_press` |
| `Control shutter` | 60   | `after previous` | Action: `release`    |
| `End loop`        | 10   | `after previous` |                      |

For infrared, use `Canon IR Trigger` instead. In bulb mode, one trigger opens the shutter and the next one closes it.

Leave enough time between photos for the camera to save each one. For bulb exposures, around 10 seconds is a good starting point, although this may vary from camera to camera.

### Running a sequence

1. Make sure the ESP is powered, and that your phone/computer is connected to its network.
2. Get the camera ready:
   - Wi-Fi: Connect the camera to the network, then use the `Connect camera` section of the interface.
   - Infrared: Put the camera in remote control mode, with the LED aimed at the IR receiver on the front of the camera.
3. Check the total time and number of shots in the `Intervalometer` section, then press `Start`. The sequence runs on the ESP, so you can close the page or disconnect.
4. Check on the progress in the `Status` section at the top, including the next action and the current cycle of each loop.
5. Press `Stop` to stop at the end of the current loop cycle. To stop right away, press `Stop immediately` afterwards. If this happens during a bulb exposure that was started over Wi-Fi, the shutter will be released. For infrared, you will need to close it yourself using the `Shutter` section, since the ESP can't tell whether it's open.

### Manual shutter control

The `Shutter` section can trigger the shutter, press and release it, or send an infrared trigger (immediate or with a 2 second delay). This is useful for checking that the camera responds before starting a sequence.

### Serial interface

The ESP can also be used over USB serial at 115200 baud. Messages are JSON objects, each on its own line.

It accepts the same commands as the web interface:

| Command                                                                                                             | Description                                                                                                                                                                                  |
| ------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `{"command": "connect", "cameraIP": "192.168.4.7"}`                                                                 | Connect to the camera                                                                                                                                                                        |
| `{"command": "triggerShutter"}`                                                                                     | Take a photo over Wi-Fi                                                                                                                                                                      |
| `{"command": "pressShutter"}`                                                                                       | Press the shutter over Wi-Fi                                                                                                                                                                 |
| `{"command": "releaseShutter"}`                                                                                     | Release the shutter over Wi-Fi                                                                                                                                                               |
| `{"command": "triggerIR", "mode": "immediate"}`                                                                     | Trigger by infrared (`mode` can also be `delayed`)                                                                                                                                           |
| `{"command": "start", "sequence": [...], "actions": [...]}`                                                         | Start a sequence (see `Intervalometer.svelte` for the format)                                                                                                                                |
| `{"command": "saveSequence", "id": "moon", "name": "Moon", "sequence": [...], "actions": [...]}`                    | Save a sequence. The ID can have up to 16 lowercase letters and digits.                                                                                                                      |
| `{"command": "startSaved", "id": "moon"}`                                                                           | Start a saved sequence                                                                                                                                                                       |
| `{"command": "loadSequence", "id": "moon"}`                                                                         | Get the actions of a saved sequence                                                                                                                                                          |
| `{"command": "deleteSequence", "id": "moon"}`                                                                       | Delete a saved sequence                                                                                                                                                                      |
| `{"command": "saveSchedule", "id": "nightly", "sequenceId": "moon", "minutes": 1260, "days": 127, "enabled": true}` | Start a saved sequence repeatedly. `minutes` is the local time in minutes after midnight, and `days` has a bit for each day of the week (Sunday is 1, Monday is 2, Tuesday is 4, and so on). |
| `{"command": "deleteSchedule", "id": "nightly"}`                                                                    | Delete a schedule                                                                                                                                                                            |
| `{"command": "stop"}`                                                                                               | Stop the sequence, or stop immediately if it's already stopping                                                                                                                              |
| `{"command": "scanWifi"}`                                                                                           | Search for Wi-Fi networks                                                                                                                                                                    |
| `{"command": "joinWifi", "ssid": "Home", "password": "..."}`                                                        | Join a Wi-Fi network                                                                                                                                                                         |
| `{"command": "forgetWifi"}`                                                                                         | Leave the network and forget its password                                                                                                                                                    |
| `{"command": "setTime", "sec": 1800000000, "ms": 0}`                                                                | Set the clock, in time since the Unix epoch. `utcOffset` (in minutes) can be added to set the time zone.                                                                                     |

The ESP sends its status after each command and action. The `Dark frame cover` and `Device power` actions are also sent over serial when they run, which allows a connected computer or microcontroller to carry them out:

```json
{
  "actionName": "Dark frame cover",
  "actionType": "SERIAL",
  "time": 0,
  "timeMode": "after previous",
  "body": { "action": "close" }
}
```

## Development

The web interface is in the `client` folder and is embedded in the firmware. After changing it, run the following in the root of the repo, then upload the firmware again:

```sh
cd client
npm install
npm run build
cd ..
python embed_resources.py
```

To work on the interface without uploading each time, run `npm run dev` in the `client` folder while connected to the ESP's network.

New types of actions can be added in `client/src/lib/actions.ts`.

## To-do

- Clean up code and migrate to Svelte 5
- Keep logs of sequences that were run (with a size limit)
- Better error handling (count number, notify user, etc.)
- Ability to connect multiple cameras?
- Other features like LCD off, more status info, etc.
- More descriptive server error codes
- Use elapsedMillis
- Rename shutterIsPressed to isShutterPressed (made this feature in a hurry)
- Support arbitrary IR sequences like this:
  https://github.com/Lucaslhm/Flipper-IRDB/blob/main/Cameras/Canon/Canon_Camera_JJC%20RM-E6A.ir
- Use something like vite-plugin-singlefile instead of manually inlining
  resources in embed_resources.py
