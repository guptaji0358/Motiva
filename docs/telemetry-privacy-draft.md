# DRAFT: Motiva performance statistics privacy terms

> **DRAFT. Not legal advice. Not published and not in force.** Have a qualified person review it for the
> countries where Motiva is offered. Fill every `[OWNER: ...]` placeholder, and only promise what the server
> really does. No production server exists yet.

Operator (data controller): [OWNER: legal entity name and address]
Contact for privacy questions: [OWNER: contact]
Effective date: [OWNER: date]

## When anything is sent

Only if you turn on **Settings > General > Help improve performance (anonymous)**. It is off by default.
When it is on, Motiva uploads statistics and asks for a performance settings file in the background:
about a minute after start, then uploads at most about every 6 hours and asks for the file about once a day.
The request for the settings file is made even when there are no statistics to upload.

## What a statistics record contains

| Field | What it is |
|---|---|
| `hour` | time of the event, rounded down to the hour |
| `kind` | image, video, GIF or other |
| `fmt` | file type from a fixed list (for example `png`, `mp4`), otherwise `other` |
| `size` | file size range (for example "up to 512 KB") |
| `res` | resolution range (720p to above 4K) or unknown |
| `stage` | download, apply, loaded, applied, failed or cancelled |
| `origin` | "loaded" records only: startup preview, your selection, wallpaper apply or playlist |
| `codec` | video only: codec name from a fixed list, or unknown |
| `fps` | video only: frame rate range |
| `ms` | how long the step took, in milliseconds (capped at 10 minutes) |
| `ok` | whether it succeeded |
| `err` | short fixed reason if not (for example `player_error`, `battery_hidden`, `shutdown`) |
| `pv` | version number of the performance settings in use |
| `gpu` | graphics card maker only (NVIDIA, AMD, Intel, other, unknown) |
| `ram` | installed memory in whole GB |
| `os` | Windows version |
| `app` | Motiva version |

Not every action creates a record: repeated video loads, downloads or image applies that look identical
are recorded once per session.

Records do **not** contain: your wallpapers or their content, file names, folder paths, web addresses,
user name, computer name, account, or any install or device identifier.

## What else reaches the server

Every internet request also carries technical information:

- **Your IP address**, visible to the server, its host and network providers. It can indicate your approximate
  location and provider and may be personal data.
- **Your system language and region** (the `Accept-Language` header, for example `en-IN`).
- A generic browser identifier (`Mozilla/5.0`), supported compression types, and the time of the request.
- When asking for settings: a short fingerprint of the settings file you already have, if any.

No cookies are stored or sent.

## Our promises about IP addresses

Delete or keep only what is true for the deployed server.

- We do not store IP addresses with statistics records.
- We do not use IP addresses to identify you, build profiles, look up location, or link records together.
- Access and security logs containing IP addresses are used only to run and protect the service and are deleted
  after [OWNER: log retention period]. This includes logs of the web server, proxy, CDN and hosting provider.
- We do not sell or share IP addresses except with processors who host the service, or where the law requires it:
  [OWNER: list of processors].

## Why we use this data

To find slow or failing steps and to tune three timing settings: how long Motiva waits to check a wallpaper,
how often it retries, and the download time limit. We do not use it for advertising.
Legal basis: [OWNER: legal basis, for example consent].

## Storage, location and sharing

- Statistics records are kept for [OWNER: retention period], then deleted or aggregated.
- Hosting region and any international transfers: [OWNER: hosting region and transfer safeguard].
- Access is limited to [OWNER: who]. We do not sell the data.

## Your choices and rights

- Turn the option off at any time. Motiva stops sending, cancels a request in progress and deletes records not
  yet uploaded from your computer.
- Turning it off does not delete records already uploaded, and a settings file already downloaded stays on your
  computer and **keeps being used**.
- Because records carry no identifier, we generally cannot find which records are yours, so we may be unable to
  show, correct or delete them individually.
- Rights you may have under local law, and how to complain: [OWNER: rights and supervisory authority].
- Children: [OWNER: age position].
- Changes to these terms: [OWNER: how users are told, and whether consent is asked again].

---

## Owner notes (remove before publishing)

Current in-app text: "Off by default. When on, Motiva shares anonymous timing and hardware-class statistics
(never your wallpapers, file names, web addresses or paths) and downloads signed performance tuning updates in
the background. Wallpapers work the same with this off or when offline."

Where it does not match actual behaviour (the code is unchanged):

1. It says "timing and hardware-class statistics". Media type, format, size and resolution ranges, codec, frame
   rate, outcomes and errors, how a video was loaded, OS, app and settings versions are sent too.
2. "Anonymous": there is no ID in the records, but the server sees the IP address and system language.
3. "Wallpapers work the same with this off": true only if no settings file was ever downloaded. After opt-out
   the stored file still loads and still changes the timing values (`ProfileStore` does not check consent).
4. Records collected while opted in are queued even with no server configured. A later build with a server would
   upload that backlog (up to 500 records).
5. No link to privacy terms is shown next to the option.
6. No cleanup step was found that removes the `perf-intel` folder on opt-out or factory reset; it can keep the
   downloaded settings file and sync timestamps.
7. The project website (`scripts/website/index.html`) says "no telemetry, no tracking". That needs updating
   before this feature goes live.

Consider asking users again for consent if the wording changes.
