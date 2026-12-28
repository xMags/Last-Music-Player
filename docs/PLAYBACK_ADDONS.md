# Addons

An addon is a small web server that brings something to the app: songs, live radio, podcasts, rows
for Home, or lyrics. People add one on the **Addons** page with its link.

What an addon and the app say to each other, version 1, is written down in
[Last Music Addons](https://github.com/xMags/Last-Music-Addons):

- [The protocol](https://github.com/xMags/Last-Music-Addons/tree/main/protocol): every call, with
  schemas and samples.
- [The kit](https://github.com/xMags/Last-Music-Addons/tree/main/sdk) for writing one in JavaScript
  or TypeScript, with a checker that tests an addon in any language.

The app's side of it is in [`src/core/addon`](../src/core/addon). A change to what the app sends or
reads goes into the protocol first. Version 1 only grows: nothing in it is removed or changes its
meaning.
