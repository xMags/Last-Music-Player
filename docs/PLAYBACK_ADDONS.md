# Playback addons

A playback addon is a small server that plays the songs the app finds. It can do more: fill
Home, answer searches, or offer podcasts and live radio. Anyone can write one and run it at
home. You add it on the **Addons** page with its link, or with its
address and key. This document is version 1 of what the two say to each other; an addon
and the app must speak the same version.

- [Address and key](#address-and-key)
- [What the addon is](#get-manifest)
- Playing: [match](#post-v1match), [prepare](#post-v1prepareid), [stream](#get-v1streamid),
  [download](#get-v1downloadid), [skips](#get-v1skipsid)
- Finding: [search](#get-v1search), [pages](#pages), [podcasts](#get-v1podcasts),
  [stations](#get-v1stations)
- Browsing: [home](#get-v1home), [moods](#get-v1moods), [radio](#post-v1radio)
- For the library: [import](#post-v1import), [lyrics](#post-v1lyrics)
- [Songs, albums and the rest](#songs-albums-and-the-rest), [errors](#errors)

## Address and key

The address starts with `https://`, or `http://` when the addon runs on the same PC or
home network. The app never follows a redirect.

Every call carries the key:

```
Authorization: Bearer <key>
```

The audio player can't send headers, so stream and download addresses carry it as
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

Says what the addon is. It must also answer without the key, because the app asks once
before anybody typed one. Asked with a key, it may name only what that key can use.

```json
{
  "name": "Example addon",
  "contract": 1,
  "capabilities": ["match", "prepare", "stream", "search", "pages"],
  "logo": "/logo.svg"
}
```

`match` and `stream` are required. An addon with only these two and `prepare` plays songs,
and the app finds them elsewhere. Everything else is optional, and the app never makes a call
whose name isn't there:

| Capability | What the app uses it for | Calls |
| --- | --- | --- |
| `match`, `prepare`, `stream` | Playing any song | The calls with these names |
| `download` | Keeping songs for Offline | `/v1/download/{id}` |
| `skips` | Passing over talking in videos | `/v1/skips/{id}` |
| `search` | The Browse page | `/v1/search` |
| `pages` | Artist, album and playlist pages | `/v1/artists/{id}`, `/v1/albums/{id}`, `/v1/playlists/{id}` |
| `podcasts` | The Podcasts page, and podcasts in a search | `/v1/podcasts`, `/v1/podcasts/{id}` |
| `stations` | The Live radio page | `/v1/stations` |
| `home` | Rows on Home | `/v1/home` |
| `moods` | Moods, genres and decades on Home | `/v1/moods`, `/v1/moods/{id}` |
| `radio` | Start mix, Keep playing and the listener's own mixes | `/v1/radio` |
| `import` | Import from link | `/v1/import` |
| `lyrics` | Lyrics, when there are none with times | `/v1/lyrics` |

The app asks for the manifest again when it starts and every 15 minutes, so something
switched on or off shows without adding the addon again. It waits up to 10 seconds.

`logo` is optional and shown on the addon's card. An addon without one gets a drawing.

- It is a path on the addon, added to its address, or a full address that starts with
  `https://`. It must open without the key.
- Use a square PNG, JPEG, WebP or SVG picture of at least 256 by 256 pixels.
- The app keeps the picture, so give a changed one a new address, such as `/logo.svg?v=2`.

### Several addons

People can add several addons and put them in an order. The app asks them from the top: the
next one is asked when the one before has nothing or can't be reached.

## `POST /v1/match`

Finds a song that came from somewhere else. Only `title` is always sent. A song the addon
itself offered, in a search or on Home, is streamed by its `id` without this call.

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
at once. The app asks for the next two songs each time a song starts, so the same one comes
more than once.

## `GET /v1/stream/{id}`

Sends the audio in a form Windows plays, such as MP3, M4A, FLAC or WebM with Opus. An MP4 or
M4A file must not be fragmented: Windows ends those as soon as they start. `Range`
requests must work, or the song can't be skipped through.

The app first asks for the headers only: any `2xx` means the song plays, anything else
makes it try the next candidate. It waits up to 30 seconds.

A live station is sent without an end and without `Content-Length`, as MP3 or AAC.

## `GET /v1/download/{id}`

The same song, for keeping. The addon may take its time to send the best sound it has. The
app saves it with the song's name, cover and lyrics inside, which MP4, MP3, FLAC, Ogg, Opus
and WAV files have room for. A WebM file plays, but holds none of them.

## `GET /v1/skips/{id}`

The parts of a video that aren't the song, such as talking before it. The app jumps over
them, and shifts the lyrics to fit.

```json
{ "skips": [{ "startMs": 0, "endMs": 21800 }] }
```

## `GET /v1/search`

| Parameter | Meaning |
| --- | --- |
| `q` | What the listener typed |
| `country` | Two letters, such as `in`: the listener's music region. Left out for the whole world |

```json
{
  "top": "artists",
  "songs": [{ "id": "abc", "title": "Example Song", "artists": ["Example Artist"] }],
  "videos": [],
  "albums": [],
  "artists": [{ "id": "a1", "name": "Example Artist" }],
  "playlists": [],
  "podcasts": []
}
```

- `songs` is required, even when it is empty. The others may be left out.
- Every list holds the best first; the app reads 60 of each.
- `top` names the list whose first entry is the best match of all: `songs`, `artists`,
  `albums` or `playlists`. The app shows it large above the others. When it is left out or
  names another list, the app shows the first song there.
- Put videos in `videos`, not between the songs. The app shows them further down.

The app waits up to 15 seconds.

## Pages

`GET /v1/artists/{id}`, `/v1/albums/{id}` and `/v1/playlists/{id}` give what a page shows. Each
takes `country`. The app waits up to 20 seconds.

An artist:

```json
{
  "id": "a1",
  "name": "Example Artist",
  "artworkUrl": "https://example.com/artist.jpg",
  "description": "A few sentences about them.",
  "songs": [],
  "albums": [],
  "singles": [],
  "videos": [],
  "playlists": [],
  "similarArtists": []
}
```

An album or a playlist, with its songs in order:

```json
{
  "id": "b1",
  "title": "Example Album",
  "artists": ["Example Artist"],
  "year": 2024,
  "description": "A few sentences about it.",
  "songs": []
}
```

The app reads the first 100 entries of each list on an artist's page, and up to 5,000 songs of
an album or a playlist.

## `GET /v1/podcasts`

Popular shows. Takes `country`.

```json
{ "podcasts": [{ "id": "p1", "title": "Example Show", "author": "Example Host" }] }
```

`GET /v1/podcasts/{id}` is a show with its episodes, the newest first:

```json
{
  "id": "p1",
  "title": "Example Show",
  "author": "Example Host",
  "description": "What it is about.",
  "episodes": [
    {
      "id": "e1",
      "title": "The first one",
      "podcast": "Example Show",
      "podcastId": "p1",
      "publishedOn": "2026-05-04",
      "durationMs": 3600000
    }
  ]
}
```

An episode is streamed and downloaded by its `id`, as a song is. The app goes on where the
listener stopped, so `Range` has to work for it too.

## `GET /v1/stations`

Live radio, the most popular first. Takes `country` for a country's stations, or `q` to look
for a name everywhere. The app reads the first 400.

```json
{
  "stations": [
    {
      "id": "s1",
      "name": "Example FM",
      "country": "IN",
      "languages": ["tamil"],
      "tags": ["pop"],
      "artworkUrl": "https://images.example.com/s1.png"
    }
  ]
}
```

The Live radio page sorts a country's stations by what they play. It reads that from the
name, the first 3 `languages` and the first 12 `tags`, all in English. A sound gets a place
on the dial with 5 stations or more. `artworkUrl` is the station's logo. It shows when it is
close to square and at least 120 pixels wide and high. Other stations get a drawn radio.

A station is streamed by its `id`. When it stops sending, the app connects again.

## `GET /v1/home`

Rows for the app's Home. Takes `country`. The app waits up to 10 seconds. When the call
fails it keeps the rows of the answer before, if there was one.

```json
{
  "rows": [
    { "id": "top", "category": "top-songs", "title": "Top songs", "country": "IN", "songs": [] },
    { "id": "stars", "category": "popular-artists", "title": "Popular artists", "artists": [] },
    { "id": "recently-added", "title": "Recently added", "songs": [] }
  ]
}
```

- A row holds one list: `songs`, `albums`, `artists`, `playlists` or `countries`.
- A row keeps its `id` from one answer to the next.
- `country` says whose list it is. Leave it out when it is the whole world's, and also when a
  country has no list of its own and gets the world's instead.
- The app reads the first 20 rows and 50 entries of each. A row without a title or entries is
  left out.

`category` says what a row is. The app then shows it once, under its own title and in its usual
place, even when several addons have it: the addon that is higher in the list fills it. A row
without a category is the addon's own. It is shown under its `title`, after the app's own
sections, and an addon gets at most 6 of them.

| Category | Holds |
| --- | --- |
| `new-songs` | Songs that came out lately |
| `new-releases` | New albums and singles |
| `biggest-hits` | Playlists of big hits |
| `popular-artists` | Artists people listen to most now |
| `top-songs` | Songs people listen to most now |
| `popular-albums` | Albums people listen to most now |
| `genre-charts` | Playlists, each the chart of one genre or language and named after it, as `Pop` |
| `countries` | Codes of countries with lists of their own, as `["IN", "US"]`. The app asks for them with `country` |

## `GET /v1/moods`

Tiles that lead to playlists. Takes `country`, and `language` for the titles, such as `hi`.

```json
{
  "moods": [{ "id": "chill", "title": "Chill", "color": "#a4c5ff" }],
  "genres": [],
  "decades": []
}
```

`GET /v1/moods/{id}` is what is behind a tile:

```json
{ "title": "Chill", "rows": [{ "title": "Featured", "playlists": [] }] }
```

## `POST /v1/radio`

Songs that go with something, best 25 to 50. The app sends one of `songId`, `artistId`,
`albumId` and `playlistId` when it came from this addon, and the details of a song as for
`/v1/match`.

```json
{ "songId": "abc", "title": "Example Song", "artists": ["Example Artist"] }
```

```json
{ "songs": [] }
```

The app calls it when a queue runs out, for **Start mix**, and for the listener's own mixes on
Home. Those are put together on the PC: a request names one song or one artist, never what
else somebody listens to.

## `POST /v1/import`

Reads the playlist or album behind an address, to keep it in the library.

```json
{ "url": "https://example.com/playlist/1" }
```

The answer is the same as for a playlist's page, with up to 5,000 songs in order. Answer `400`
when the addon can't read such links, and `404` when the list is private or gone; the app tells
the listener which it was. It waits up to 3 minutes.

## `POST /v1/lyrics`

Takes the same as `/v1/match`, and `songId` when the song came from this addon.

```json
{ "text": "First line\nSecond line", "source": "Example Lyrics" }
```

The app shows `source` below the text. It asks only when it found no lyrics with times. Answer
`404` when there are none.

## Songs, albums and the rest

Everything is looked up by `id`, a text of up to 200 characters that means something only to
this addon. It must keep working, because the app stores it with liked songs and playlists.
Leave out what isn't known.

```json
{
  "id": "abc",
  "title": "Example Song",
  "artists": ["Example Artist"],
  "artistId": "a1",
  "album": "Example Album",
  "albumId": "b1",
  "durationMs": 213000,
  "artworkUrl": "https://addon.example.com/covers/abc.jpg"
}
```

| Kind | Required | Optional |
| --- | --- | --- |
| Song | `id`, `title`, `artists` | `artistId` (the first artist's), `album`, `albumId`, `durationMs`, `artworkUrl` |
| Album | `id`, `title` | `artists`, `kind` (`album`, `single` or `ep`), `year`, `artworkUrl` |
| Artist | `id`, `name` | `artworkUrl` |
| Playlist | `id`, `title` | `owner`, `songCount`, `artworkUrl` |
| Podcast | `id`, `title` | `author`, `artworkUrl` |
| Episode | `id`, `title`, `podcast` | `podcastId`, `publishedOn`, `durationMs`, `artworkUrl` |
| Station | `id`, `name` | `country`, `languages`, `tags`, `artworkUrl` |

- An entry without what is required is left out.
- `artworkUrl` must open without the key, because the app stores it. It is on the addon's
  own host or starts with `https://`.
- `artistId` and `albumId` are what makes **Go to artist** and **Go to album** open a page.

## Errors

| Status | What the app does |
| --- | --- |
| `401` | Asks the next addon, and says on the Addons page that the key no longer works |
| `404` | Takes it that there is nothing |
| Any other | Asks the next addon |
