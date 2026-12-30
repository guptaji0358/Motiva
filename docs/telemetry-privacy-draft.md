# DRAFT: Motiva performance statistics privacy terms

> **DRAFT. Not legal advice. Not published and not in force.** Have a qualified person review it for the
> countries where Motiva is offered. Fill every `[OWNER: ...]` placeholder, and only promise what the server
> really does. The server at perf.roveuth.com is running since 2026-12-30: publish these terms before releasing a
> build that points to it.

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
  Cloudflare, which runs the server and its database (proposed; [OWNER: any other processors]).

## Why we use this data

To find slow or failing steps and to tune three timing settings: how long Motiva waits to check a wallpaper,
how often it retries, and the download time limit. We do not use it for advertising.
Legal basis (proposed, to be confirmed by a qualified person): your consent, given by turning the option on. You
can withdraw it at any time by turning the option off.

## Storage, location and sharing

- Statistics records are kept for 90 days, counted from the day the server receives them, then deleted. The database keeps a restorable history, so deleted records can
  still be recovered for up to 30 days.
- Records are stored in a Cloudflare D1 database in the Asia-Pacific region; requests pass through Cloudflare's
  worldwide network. [OWNER: international transfer safeguard].
- Access is limited to [OWNER: who]. We do not sell the data.

## Your choices and rights

- Turn the option off at any time. Motiva stops sending, cancels a request in progress and deletes records not
  yet uploaded from your computer.
- Turning it off does not delete records already uploaded. A settings file already downloaded stays on your
  computer but **is not used**: Motiva runs with its default timing until you turn the option on again, which may
  bring that file back into use.
- Because records carry no identifier, we generally cannot find which records are yours, so we may be unable to
  show, correct or delete them individually.
- Rights you may have under local law, and how to complain: [OWNER: rights and supervisory authority].
- Children: [OWNER: age position].
- Changes to these terms (proposed, to be confirmed): if a change adds data or a new purpose, we ask for your consent
  again before it applies to you. [OWNER: how users are told].

---

## Owner notes (remove before publishing)

The in-app text (tooltip on the option in `SettingsDialog.cpp`) lists the record fields, says the server sees the IP
address and system language, and says that off means no upload, no download and default tuning. Keep it, this
draft and `PerfProbe::buildLine` in step. The website states that statistics are opt-in and no server runs yet.

Open points:

1. The option is still labelled "(anonymous)": records carry no ID, but the server sees the IP address and system
   language.
2. Records collected while opted in are queued even with no server configured. A later build with a server would
   upload that backlog (up to 500 records).
3. No link to privacy terms is shown next to the option.
4. No cleanup step was found that removes the `perf-intel` folder on opt-out or factory reset; it can keep the
   downloaded settings file (unused while off) and sync timestamps.
5. The 90 days is the reference server's default (`--retention-days 90`, whole day files, purged at start and
   hourly). The deployed server must use the same value, and any backup of its data folder must expire too.
6. The app stores consent as a single on/off value with no terms version, so it cannot ask again by itself. A release
   that adds data or a purpose must reset the option or add that prompt, or the proposed wording on changes must go.

7. If the server is the Cloudflare Worker (`scripts/tools/perf-worker`, proposed address perf.roveuth.com):
   name Cloudflare as a processor, and say deleted records can be restored for 7 days (Free) or 30 days (Paid).

Consider asking users again for consent if the wording changes.
