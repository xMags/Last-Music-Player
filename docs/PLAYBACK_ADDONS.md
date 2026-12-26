# Playback addons

A playback addon is a small server that plays the songs the app finds. Anyone can
write one and run it at home. You add it on the **Addons** page with its link, or with its
address and key. This document is version 1 of what the two say to each other; an addon
and the app must speak the same version.

## Address and key

The address starts with `https://`, or `http://` when the addon runs on the same PC or
home network. The app never follows a redirect.

Every call except `/manifest` carries the key:

```
Authorization: Bearer <key>
```

The audio player can't send headers, so stream addresses carry it as
`?access_token=<key>` instead. The addon must accept both, and answer `401` to a wrong
key before it looks at anything else in the request.

### A link that holds both

An addon may give people one link instead:

```
https://music.example.com/<key>/manifest.json
```

The app takes off `/manifest.json`. The last part of what is left is the key, and
everything before it is the address. From then on it makes the same calls as with an
address and a key; it never asks for the link itself.

## `GET /manifest`

Says what the addon is. Sent without the key.

```json
{
  "name": "Example addon",
  "contract": 1,
  "capabilities": ["match", "prepare", "stream"],
  "logo": "/logo.svg"
}
```

`match` and `stream` are required; `home` says the addon has rows for the app's Home. The
app waits up to 10 seconds.

`logo` is optional and shown on the addon's card. An addon without one gets a drawing.

- It is a path on the addon, added to its address, or a full address that starts with
  `https://`. It must open without the key.
- Use a square PNG, JPEG, WebP or SVG picture of at least 256 by 256 pixels.
- The app keeps the picture, so give a changed one a new address, such as `/logo.svg?v=2`.

## `POST /v1/match`

Finds a song. Only `title` is always sent.

```json
{
  "title": "Example Song",
  "artists": ["Example Artist"],
  "album": "Example Album",
  "durationMs": 213000,
  "musicBrainzId": "b1a9c0e9-d987-4042-ae91-78d6a3267d69"
}
```

A request without a title is answered with `400`. The answer lists the candidates, the
most likely first; the app reads the first 10 and waits up to 15 seconds.

```json
{
  "candidates": [
    { "id": "abc", "title": "Example Song", "artist": "Example Artist", "durationMs": 214000 }
  ]
}
```

The app chooses. It plays a candidate only when:

- its title holds the song's name, and its title or `artist` the main artist's;
- it is the same kind of recording: no live version, cover, remix or edit unless that
  was asked for;
- the lengths are within 10 seconds of each other, when both are known.

An empty list means the addon doesn't have the song. The app then asks the next addon.

## `POST /v1/prepare/{id}`

Asks for a song to be made ready, usually the next in the queue. Answered with any `2xx`
at once.

## `GET /v1/stream/{id}`

Sends the audio in a form Windows plays, such as MP3, M4A or WebM with Opus. An MP4 or
M4A file must not be fragmented: Windows ends those as soon as they start. `Range`
requests must work, or the song can't be skipped through.

The app first asks for the headers only: any `2xx` means the song plays, anything else
makes it try the next candidate. It waits up to 30 seconds.

## `GET /v1/home`

Optional: rows for the app's Home, such as recently added music or playlists. Asked only
when the manifest names `home`. The app waits up to 10 seconds, and shows no rows when the
call fails.

```json
{
  "rows": [
    {
      "id": "recently-added",
      "title": "Recently added",
      "songs": [
        {
          "id": "abc",
          "title": "Example Song",
          "artists": ["Example Artist"],
          "album": "Example Album",
          "durationMs": 213000,
          "artworkUrl": "https://addon.example.com/covers/abc.jpg"
        }
      ]
    }
  ]
}
```

- The app reads the first 6 rows and the first 50 songs of each. A row without a title or
  songs is left out.
- A row keeps its `id` from one answer to the next.
- A song needs `id`, `title` and one artist. The app streams it from `/v1/stream/{id}`
  without asking `/v1/match`, so its `id` must keep working.
- `artworkUrl` must open without the key, because the app stores it. It is on the addon's
  own host or starts with `https://`.
