// Generated from the design's icon tables. Path data is in a 24 x 24 view box.
#include "ui/icons/IconData.h"

namespace lmp::ui::icondata {

// Outline icons, stroked with the text colour at 1.6.
const std::vector<IconEntry>& lineIcons()
{
    static const std::vector<IconEntry> entries{
        {"home",
         {
            {"M3 11l9-8 9 8 M5 9.5V20a1 1 0 0 0 1 1h4v-6h4v6h4a1 1 0 0 0 1-1V9.5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"browse",
         {
            {"M4 11A7 7 0 1 0 18 11A7 7 0 1 0 4 11Z M20 20l-3.5-3.5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"library",
         {
            {"M5 3H7A1 1 0 0 1 8 4V20A1 1 0 0 1 7 21H5A1 1 0 0 1 4 20V4A1 1 0 0 1 5 3Z M11 3H13A1 1 0 0 1 14 4V20A1 1 0 0 1 13 21H11A1 1 0 0 1 10 20V4A1 1 0 0 1 11 3Z M17 4l3.5 1-3 16.5L14 20",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"settings",
         {
            {"M9 12A3 3 0 1 0 15 12A3 3 0 1 0 9 12Z M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.8-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1-1.5 1.7 1.7 0 0 0-1.8.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.8 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1 1.7 1.7 0 0 0-.3-1.8l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.8.3h0a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.8-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.8v0a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"heart",
         {
            {"M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"heart-fill",
         {
            {"M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"play",
         {
            {"M6 4 L20 12 L6 20 L6 4Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"pause",
         {
            {"M7 4H9A1 1 0 0 1 10 5V19A1 1 0 0 1 9 20H7A1 1 0 0 1 6 19V5A1 1 0 0 1 7 4Z M15 4H17A1 1 0 0 1 18 5V19A1 1 0 0 1 17 20H15A1 1 0 0 1 14 19V5A1 1 0 0 1 15 4Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        // The player's own buttons: solid shapes with softened corners.
        {"player-play",
         {
            {"M7 5 L19 12 L7 19Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 2.4, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-pause",
         {
            {"M7.6 5.4V18.6 M16.4 5.4V18.6",
             IconPaint::None, {}, IconPaint::Current, {}, 4.4, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"skip-back",
         {
            {"M10.8 7.4 L2.4 12 L10.8 16.6Z M21.6 7.4 L13.2 12 L21.6 16.6Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"skip-fwd",
         {
            {"M2.4 7.4 L10.8 12 L2.4 16.6Z M13.2 7.4 L21.6 12 L13.2 16.6Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-shuffle",
         {
            {"M2.5 7H5.4C7 7 8.4 7.8 9.3 9.1L13.1 14.9C14 16.2 15.4 17 17 17H21 M2.5 17H5.4C7 17 8.4 16.2 9.3 14.9 M13.1 9.1C14 7.8 15.4 7 17 7H21 M18.3 3.9L21.4 7L18.3 10.1 M18.3 13.9L21.4 17L18.3 20.1",
             IconPaint::None, {}, IconPaint::Current, {}, 2, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-repeat",
         {
            {"M17.2 2.6L20.6 6L17.2 9.4 M3 11.4V10A4 4 0 0 1 7 6H20 M6.8 21.4L3.4 18L6.8 14.6 M21 12.6V14A4 4 0 0 1 17 18H4",
             IconPaint::None, {}, IconPaint::Current, {}, 2, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        // The buttons of the player bar and the full-screen player: outlines drawn for 22px.
        {"player-heart",
         {
            {"M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-heart-fill",
         {
            {"M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-share",
         {
            {"M12 15V3.5 M7.8 7.5L12 3.3l4.2 4.2 M5 12v6.5A2 2 0 0 0 7 20.5h10a2 2 0 0 0 2-2V12",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-download",
         {
            {"M3 12A9 9 0 1 0 21 12A9 9 0 1 0 3 12Z M12 7.5v8 M8.5 12.5L12 16L15.5 12.5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-sleep",
         {
            {"M4.1 13.1A7.9 7.9 0 1 0 19.9 13.1A7.9 7.9 0 1 0 4.1 13.1Z M2.9 6.1L6 3.5 M21.1 6.1L18 3.5 M9.7 10.3h4.6l-4.6 5.6h4.6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-lyrics",
         {
            {"M6.5 3.8h11A3.5 3.5 0 0 1 21 7.3v6.4a3.5 3.5 0 0 1-3.5 3.5h-5.2l-3.7 3.3a0.6 0.6 0 0 1-1-0.45V17.2H6.5A3.5 3.5 0 0 1 3 13.7V7.3a3.5 3.5 0 0 1 3.5-3.5z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
            {"M9.2 11.9a1.55 1.55 0 1 1 1.62-1.55c0 1.9-0.9 3.15-2.15 3.8-0.4 0.2-0.75-0.25-0.45-0.6 0.45-0.5 0.8-1 0.98-1.65z M14.5 11.9a1.55 1.55 0 1 1 1.62-1.55c0 1.9-0.9 3.15-2.15 3.8-0.4 0.2-0.75-0.25-0.45-0.6 0.45-0.5 0.8-1 0.98-1.65z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-queue",
         {
            {"M8.5 5.8H21 M8.5 12H21 M8.5 18.2H21",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
            {"M2.55 5.8A1.45 1.45 0 1 0 5.45 5.8A1.45 1.45 0 1 0 2.55 5.8Z M2.55 12A1.45 1.45 0 1 0 5.45 12A1.45 1.45 0 1 0 2.55 12Z M2.55 18.2A1.45 1.45 0 1 0 5.45 18.2A1.45 1.45 0 1 0 2.55 18.2Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-radio",
         {
            {"M10 12A2 2 0 1 0 14 12A2 2 0 1 0 10 12Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
            {"M8.5 8.5a5 5 0 0 0 0 7 M15.5 8.5a5 5 0 0 1 0 7 M5.6 5.6a9 9 0 0 0 0 12.8 M18.4 5.6a9 9 0 0 1 0 12.8",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-devices",
         {
            {"M20.5 5.2H5A1.8 1.8 0 0 0 3.2 7v10 M1.5 18.8h11 M17.2 9h3.8a1.4 1.4 0 0 1 1.4 1.4v7.2A1.4 1.4 0 0 1 21 19h-3.8a1.4 1.4 0 0 1-1.4-1.4v-7.2A1.4 1.4 0 0 1 17.2 9z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-fullscreen",
         {
            {"M8 3H5a2 2 0 0 0-2 2v3 M16 3h3a2 2 0 0 1 2 2v3 M8 21H5a2 2 0 0 1-2-2v-3 M16 21h3a2 2 0 0 0 2-2v-3",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-fullscreen-exit",
         {
            {"M8 3v3a2 2 0 0 1-2 2H3 M16 3v3a2 2 0 0 0 2 2h3 M8 21v-3a2 2 0 0 0-2-2H3 M16 21v-3a2 2 0 0 1 2-2h3",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-volume",
         {
            {"M11 5.7v12.6a0.8 0.8 0 0 1-1.32 0.61L6.3 15.9H4a1.5 1.5 0 0 1-1.5-1.5V9.6A1.5 1.5 0 0 1 4 8.1h2.3l3.38-3.01A0.8 0.8 0 0 1 11 5.7z M14.2 9.7a4 4 0 0 1 0 4.6 M16.9 7.4a7.7 7.7 0 0 1 0 9.2 M19.6 5.2a11.3 11.3 0 0 1 0 13.6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-volume-half",
         {
            {"M11 5.7v12.6a0.8 0.8 0 0 1-1.32 0.61L6.3 15.9H4a1.5 1.5 0 0 1-1.5-1.5V9.6A1.5 1.5 0 0 1 4 8.1h2.3l3.38-3.01A0.8 0.8 0 0 1 11 5.7z M14.2 9.7a4 4 0 0 1 0 4.6 M16.9 7.4a7.7 7.7 0 0 1 0 9.2",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-volume-low",
         {
            {"M11 5.7v12.6a0.8 0.8 0 0 1-1.32 0.61L6.3 15.9H4a1.5 1.5 0 0 1-1.5-1.5V9.6A1.5 1.5 0 0 1 4 8.1h2.3l3.38-3.01A0.8 0.8 0 0 1 11 5.7z M14.2 9.7a4 4 0 0 1 0 4.6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"player-volume-mute",
         {
            {"M11 5.7v12.6a0.8 0.8 0 0 1-1.32 0.61L6.3 15.9H4a1.5 1.5 0 0 1-1.5-1.5V9.6A1.5 1.5 0 0 1 4 8.1h2.3l3.38-3.01A0.8 0.8 0 0 1 11 5.7z M15 9.5l5 5 M20 9.5l-5 5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.9, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"infinity-strong",
         {
            {"M6 16c5 0 7-8 12-8a4 4 0 0 1 0 8c-5 0-7-8-12-8a4 4 0 1 0 0 8",
             IconPaint::None, {}, IconPaint::Current, {}, 2.2, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        // Back and ahead by some seconds: SkipSecondsText writes how many.
        {"seconds-back",
         {
            {"M5.2 7.2A9 9 0 1 1 3 13 M5 3v4.4h4.4",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"seconds-ahead",
         {
            {"M18.8 7.2A9 9 0 1 0 21 13 M19 3v4.4h-4.4",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"shuffle",
         {
            {"M16 3 L21 3 L21 8 M4 20L21 3 M21 16 L21 21 L16 21 M15 15L21 21 M4 4L9 9",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        // The lossless mark: as wide as the view box, about two thirds as tall.
        {"lossless",
         {
            {"M12.809 5.739C14.741 5.739 15.902 8.006 16.766 10.409L16.85 10.646L16.933 10.883L17.013 11.12C17.279 11.91 17.518 12.692 17.746 13.39C18.271 11.204 17.996 10.735 18.558 10.735C18.768 10.735 18.979 10.877 18.979 11.136C18.979 11.241 18.808 12.353 18.571 13.467L18.527 13.669L18.482 13.87C18.405 14.203 18.324 14.525 18.241 14.809C20.658 21.142 22.453 12.8 22.655 11.095C22.685 10.849 22.87 10.735 23.058 10.735C23.308 10.735 23.513 10.923 23.473 11.207C23.041 13.964 22.375 18.261 19.639 18.261C18.128 18.261 17.279 17.079 16.609 15.725C16.143 14.81 15.747 13.723 15.383 12.629L15.296 12.367C15.268 12.279 15.239 12.192 15.211 12.104L15.126 11.843C14.297 9.278 13.594 6.901 12.517 6.901C11.99 6.901 11.6 7.451 11.573 7.451C11.523 7.451 11.484 7.227 10.992 6.613C11.46 6.079 12.105 5.739 12.809 5.739ZM3.847 5.746C8.157 5.746 8.54 17.115 10.979 17.115C11.265 17.115 11.574 16.942 11.911 16.549C12.098 16.865 12.289 17.146 12.487 17.393C12 17.949 11.395 18.26 10.636 18.26C7.911 18.26 6.74 13.697 5.733 10.616C5.496 11.605 5.372 12.499 5.324 12.9C5.294 13.156 5.107 13.272 4.919 13.272C4.71 13.272 4.499 13.129 4.499 12.874C4.499 12.855 4.5 12.835 4.503 12.815C4.642 11.802 4.924 10.268 5.238 9.198C4.819 8.1 4.296 6.9 3.524 6.9C1.967 6.9 1.076 10.813 0.825 12.9C0.795 13.156 0.608 13.272 0.42 13.272C0.211 13.272 -0 13.129 -0 12.874C-0 12.855 0.001 12.835 0.004 12.815C0.04 12.552 0.078 12.285 0.121 12.016L0.158 11.785C0.164 11.747 0.17 11.708 0.177 11.669L0.216 11.437C0.71 8.611 1.63 5.746 3.847 5.746ZM8.318 5.74C9.092 5.74 9.922 6.142 10.638 7.087C10.678 7.133 11.079 7.756 11.206 7.972C11.643 8.765 12.024 9.733 12.376 10.741L12.467 11.004C13.476 13.954 14.254 17.129 15.466 17.129C15.753 17.129 16.065 16.951 16.41 16.549C16.597 16.865 16.788 17.146 16.986 17.393C16.501 17.948 15.895 18.26 15.135 18.26C10.852 18.26 10.386 6.897 8.027 6.897C7.494 6.897 7.1 7.451 7.073 7.451C7.024 7.451 6.985 7.227 6.493 6.614C6.973 6.065 7.623 5.74 8.318 5.74Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1, true, Qt::FlatCap, Qt::MiterJoin},
         }},
        {"repeat",
         {
            {"M17 1 L21 5 L17 9 M3 11V9a4 4 0 0 1 4-4h14 M7 23 L3 19 L7 15 M21 13v2a4 4 0 0 1-4 4H3",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"volume",
         {
            {"M11 5 L6 9 L2 9 L2 15 L6 15 L11 19 L11 5Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M15.5 8.5a5 5 0 0 1 0 7 M18 6a8 8 0 0 1 0 12",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"lyrics-language",
         {
            {"M4 3.5h8.5a1.5 1.5 0 0 1 1.5 1.5V7 M8 14.5l-3.5 3v-3H4A1.5 1.5 0 0 1 2.5 13V5A1.5 1.5 0 0 1 4 3.5 M5 11.5L7.3 6l2 4.5 M5.8 9.7H9 M11.5 9H20a1.5 1.5 0 0 1 1.5 1.5v7A1.5 1.5 0 0 1 20 19h-.5v2.8L16 19h-4.5A1.5 1.5 0 0 1 10 17.5v-7A1.5 1.5 0 0 1 11.5 9z M12.7 12h6 M15.7 10.8V12 M17.5 12c-.5 2-2.3 3.8-4.6 4.6 M14 12.2c.8 1.9 2.4 3.5 4.5 4.3",
             IconPaint::None, {}, IconPaint::Current, {}, 1.4, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"queue",
         {
            {"M8 6L21 6 M8 12L21 12 M8 18L21 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M3 6A1 1 0 1 0 5 6A1 1 0 1 0 3 6Z M3 12A1 1 0 1 0 5 12A1 1 0 1 0 3 12Z M3 18A1 1 0 1 0 5 18A1 1 0 1 0 3 18Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"eq",
         {
            {"M6 20L6 12 M12 20L12 4 M18 20L18 15",
             IconPaint::None, {}, IconPaint::Current, {}, 2.4, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"cast",
         {
            {"M3 8V6a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2h-8 M3 12a6 6 0 0 1 6 6 M3 16a2 2 0 0 1 2 2",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"pip",
         {
            {"M5 5H19A2 2 0 0 1 21 7V17A2 2 0 0 1 19 19H5A2 2 0 0 1 3 17V7A2 2 0 0 1 5 5Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M13 11H18A1 1 0 0 1 19 12V16A1 1 0 0 1 18 17H13A1 1 0 0 1 12 16V12A1 1 0 0 1 13 11Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"chevron",
         {
            {"M9 6 L15 12 L9 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"close",
         {
            {"M6 6L18 18 M18 6L6 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"list",
         {
            {"M8 6L21 6 M8 12L21 12 M8 18L21 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M3 6A1 1 0 1 0 5 6A1 1 0 1 0 3 6Z M3 12A1 1 0 1 0 5 12A1 1 0 1 0 3 12Z M3 18A1 1 0 1 0 5 18A1 1 0 1 0 3 18Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"grid",
         {
            {"M4 3H9A1 1 0 0 1 10 4V9A1 1 0 0 1 9 10H4A1 1 0 0 1 3 9V4A1 1 0 0 1 4 3Z M15 3H20A1 1 0 0 1 21 4V9A1 1 0 0 1 20 10H15A1 1 0 0 1 14 9V4A1 1 0 0 1 15 3Z M4 14H9A1 1 0 0 1 10 15V20A1 1 0 0 1 9 21H4A1 1 0 0 1 3 20V15A1 1 0 0 1 4 14Z M15 14H20A1 1 0 0 1 21 15V20A1 1 0 0 1 20 21H15A1 1 0 0 1 14 20V15A1 1 0 0 1 15 14Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"sort",
         {
            {"M4 6L20 6 M7 12L17 12 M10 18L14 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"star",
         {
            {"M12 3.4l2.65 5.45 5.95.83-4.33 4.17 1.05 5.9L12 16.9l-5.32 2.85 1.05-5.9L3.4 9.68l5.95-.83Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"star-fill",
         {
            {"M12 3.4l2.65 5.45 5.95.83-4.33 4.17 1.05 5.9L12 16.9l-5.32 2.85 1.05-5.9L3.4 9.68l5.95-.83Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"plus",
         {
            {"M12 5L12 19 M5 12L19 12",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"more",
         {
            {"M3.6 12A1.4 1.4 0 1 0 6.4 12A1.4 1.4 0 1 0 3.6 12Z M10.6 12A1.4 1.4 0 1 0 13.4 12A1.4 1.4 0 1 0 10.6 12Z M17.6 12A1.4 1.4 0 1 0 20.4 12A1.4 1.4 0 1 0 17.6 12Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"radio",
         {
            {"M10 12A2 2 0 1 0 14 12A2 2 0 1 0 10 12Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M8.5 8.5a5 5 0 0 0 0 7M15.5 8.5a5 5 0 0 1 0 7M5.6 5.6a9 9 0 0 0 0 12.8M18.4 5.6a9 9 0 0 1 0 12.8",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"flame",
         {
            {"M12.6 1.6c.6 3.6-1.3 5.6-3.4 7.6C6.9 11.3 4.4 13.4 4.4 16.6A7.6 7.6 0 0 0 12 22.6a7.6 7.6 0 0 0 7.6-7.4c0-3.5-1.7-6.1-3.8-8.3.2 2.1-.6 3.6-2 4.5.1-3.9-.4-7.2-1.2-9.8zM12 13.6c-1.7 1.6-3 2.9-3 4.8a3 3 0 0 0 6 0c0-1.9-1.3-3.2-3-4.8z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, true, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"clock-plus",
         {
            {"M10 2.2a7.8 7.8 0 1 0 0 15.6 7.8 7.8 0 1 0 0-15.6zM9.05 5.9a.95.95 0 0 1 1.9 0v3.55l2.55 1.5a.95.95 0 0 1-.97 1.64l-3.02-1.78a.95.95 0 0 1-.46-.82z M18.05 14.6a.95.95 0 0 1 1.9 0v3.05H23a.95.95 0 0 1 0 1.9h-3.05v3.05a.95.95 0 0 1-1.9 0v-3.05H15a.95.95 0 0 1 0-1.9h3.05z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, true, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"sparkle",
         {
            {"M12 3v18M3 12h18M5.6 5.6l12.8 12.8M5.6 18.4 18.4 5.6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"history",
         {
            {"M3 12a9 9 0 1 0 3-6.7 M3 4 L3 9 L8 9 M12 7 L12 12 L15 14",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"logout",
         {
            {"M10 17l5-5-5-5 M15 12H3 M21 3v18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"link",
         {
            {"M10 13a5 5 0 0 0 7.54.54l3-3a5 5 0 0 0-7.07-7.07l-1.72 1.71 M14 11a5 5 0 0 0-7.54-.54l-3 3a5 5 0 0 0 7.07 7.07l1.71-1.71",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"music-note",
         {
            {"M9 18V5l12-2v13",
             IconPaint::None, {}, IconPaint::Current, {}, 1.8, false, Qt::RoundCap, Qt::RoundJoin},
            {"M3 18A3 3 0 1 0 9 18A3 3 0 1 0 3 18Z M15 16A3 3 0 1 0 21 16A3 3 0 1 0 15 16Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"wifi-off",
         {
            {"M2 8.8a15 15 0 0 1 20 0 M5 12.5a10 10 0 0 1 14 0 M8.5 16.1a5 5 0 0 1 7 0",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M12 20h.01",
             IconPaint::None, {}, IconPaint::Current, {}, 2.4, false, Qt::RoundCap, Qt::RoundJoin},
            {"M3 3l18 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"mail",
         {
            {"M20 6H4v12h16z M4 7l8 6 8-6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"lock",
         {
            {"M7 11H17A2 2 0 0 1 19 13V18A2 2 0 0 1 17 20H7A2 2 0 0 1 5 18V13A2 2 0 0 1 7 11Z M8 11V7a4 4 0 0 1 8 0v4",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"eye",
         {
            {"M1 12s4-7 11-7 11 7 11 7-4 7-11 7-11-7-11-7z M9 12A3 3 0 1 0 15 12A3 3 0 1 0 9 12Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"alert",
         {
            {"M2 12A10 10 0 1 0 22 12A10 10 0 1 0 2 12Z M12 8v5M12 16h.01",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"sun",
         {
            {"M8 12A4 4 0 1 0 16 12A4 4 0 1 0 8 12Z M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"moon",
         {
            {"M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"sunrise",
         {
            {"M12 2v7 M8.5 5.5l3.5-3.5 3.5 3.5 M4.9 10.9l1.4 1.4M2 18h2M20 18h2M19.1 10.9l-1.4 1.4 M22 22H2 M16 18a4 4 0 0 0-8 0",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"sunset",
         {
            {"M12 2v7 M8.5 5.5l3.5 3.5 3.5-3.5 M4.9 10.9l1.4 1.4M2 18h2M20 18h2M19.1 10.9l-1.4 1.4 M22 22H2 M16 18a4 4 0 0 0-8 0",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"play-next",
         {
            {"M4 5 L13 11 L4 17 L4 5Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M16 6L21 6 M16 11L21 11 M11 18L21 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"queue-add",
         {
            {"M3 6L15 6 M3 11L15 11 M3 16L10 16 M18 13L18 21 M14 17L22 17",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"playlist-add",
         {
            {"M3 6L15 6 M3 11L11 11 M15 11v8",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M10 19A2.5 2.5 0 1 0 15 19A2.5 2.5 0 1 0 10 19Z",
             IconPaint::Current, {}, IconPaint::None, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M15 11l4-1.2 M19 15L19 21 M16 18L22 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"person",
         {
            {"M8 8A4 4 0 1 0 16 8A4 4 0 1 0 8 8Z M4 21a8 8 0 0 1 16 0",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"person-plus",
         {
            {"M6 8A4 4 0 1 0 14 8A4 4 0 1 0 6 8Z M2 21a8 8 0 0 1 14.5-4.7 M19 14L19 22 M15 18L23 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"person-minus",
         {
            {"M6 8A4 4 0 1 0 14 8A4 4 0 1 0 6 8Z M2 21a8 8 0 0 1 14.5-4.7 M15 18L23 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"album",
         {
            {"M3 12A9 9 0 1 0 21 12A9 9 0 1 0 3 12Z M9.5 12A2.5 2.5 0 1 0 14.5 12A2.5 2.5 0 1 0 9.5 12Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"share",
         {
            {"M12 3v12 M7 8 L12 3 L17 8 M5 13v6a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2v-6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"info",
         {
            {"M3 12A9 9 0 1 0 21 12A9 9 0 1 0 3 12Z M12 11v6M12 7.5h.01",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"minus-circle",
         {
            {"M3 12A9 9 0 1 0 21 12A9 9 0 1 0 3 12Z M8 12h8",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"open",
         {
            {"M14 4h6v6 M20 4l-9 9 M18 14v5a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1h5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"trash",
         {
            {"M4 7h16 M9 7V4h6v3 M6 7l1 13h10l1-13 M10 11v6M14 11v6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"arrow-up",
         {
            {"M12 19L12 5 M6 11 L12 5 L18 11",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"bookmark",
         {
            {"M6 3.5h12a1 1 0 0 1 1 1V21l-7-4.6L5 21V4.5a1 1 0 0 1 1-1z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"bookmark-fill",
         {
            {"M6 3.5h12a1 1 0 0 1 1 1V21l-7-4.6L5 21V4.5a1 1 0 0 1 1-1z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"arrow-down",
         {
            {"M12 5L12 19 M6 13 L12 19 L18 13",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"download",
         {
            {"M3 12A9 9 0 1 0 21 12A9 9 0 1 0 3 12Z M12 7.5v8 M8.5 12.5 L12 16 L15.5 12.5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"download-done", {}}, // drawn in code, see IconSet
        {"check",
         {
            {"M5 12.5 L10 17.5 L19 7",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"devices",
         {
            {"M5 4H11A2 2 0 0 1 13 6V18A2 2 0 0 1 11 20H5A2 2 0 0 1 3 18V6A2 2 0 0 1 5 4Z M5.5 14A2.5 2.5 0 1 0 10.5 14A2.5 2.5 0 1 0 5.5 14Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M7.4 8A0.6 0.6 0 1 0 8.6 8A0.6 0.6 0 1 0 7.4 8Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M16.5 8H19.5A1.5 1.5 0 0 1 21 9.5V18.5A1.5 1.5 0 0 1 19.5 20H16.5A1.5 1.5 0 0 1 15 18.5V9.5A1.5 1.5 0 0 1 16.5 8Z M17.5 17L18.5 17",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"chart",
         {
            {"M5 20V12 M12 20V4 M19 20V15",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"desktop",
         {
            {"M5 4H19A2 2 0 0 1 21 6V14A2 2 0 0 1 19 16H5A2 2 0 0 1 3 14V6A2 2 0 0 1 5 4Z M12 16v4 M8 20h8",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"laptop",
         {
            {"M5.5 5H18.5A1.5 1.5 0 0 1 20 6.5V14.5A1.5 1.5 0 0 1 18.5 16H5.5A1.5 1.5 0 0 1 4 14.5V6.5A1.5 1.5 0 0 1 5.5 5Z M2 19h20",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"phone",
         {
            {"M9 3H15A2 2 0 0 1 17 5V19A2 2 0 0 1 15 21H9A2 2 0 0 1 7 19V5A2 2 0 0 1 9 3Z M11 18L13 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"browser",
         {
            {"M5 4H19A2 2 0 0 1 21 6V18A2 2 0 0 1 19 20H5A2 2 0 0 1 3 18V6A2 2 0 0 1 5 4Z M3 9h18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M5.4 6.5A0.6 0.6 0 1 0 6.6 6.5A0.6 0.6 0 1 0 5.4 6.5Z M7.9 6.5A0.6 0.6 0 1 0 9.1 6.5A0.6 0.6 0 1 0 7.9 6.5Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"speaker",
         {
            {"M7 3H17A2 2 0 0 1 19 5V19A2 2 0 0 1 17 21H7A2 2 0 0 1 5 19V5A2 2 0 0 1 7 3Z M8.5 14A3.5 3.5 0 1 0 15.5 14A3.5 3.5 0 1 0 8.5 14Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M11 7.5A1 1 0 1 0 13 7.5A1 1 0 1 0 11 7.5Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        // The Settings rows' icons, from Lucide (ISC licence).
        {"palette",
         {
            {"M12 2C6.5 2 2 6.5 2 12s4.5 10 10 10c.926 0 1.648-.746 1.648-1.688 0-.437-.18-.835-.437-1.125-.29-.289-.438-.652-.438-1.125a1.64 1.64 0 0 1 1.668-1.668h1.996c3.051 0 5.555-2.503 5.555-5.554C21.965 6.012 17.461 2 12 2z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
            {"M13 6.5A0.5 0.5 0 1 0 14 6.5A0.5 0.5 0 1 0 13 6.5Z M17 10.5A0.5 0.5 0 1 0 18 10.5A0.5 0.5 0 1 0 17 10.5Z M8 7.5A0.5 0.5 0 1 0 9 7.5A0.5 0.5 0 1 0 8 7.5Z M6 12.5A0.5 0.5 0 1 0 7 12.5A0.5 0.5 0 1 0 6 12.5Z",
             IconPaint::Current, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"window",
         {
            {"M4 4H20A2 2 0 0 1 22 6V18A2 2 0 0 1 20 20H4A2 2 0 0 1 2 18V6A2 2 0 0 1 4 4Z M10 4v4 M2 8h20 M6 4v4",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"brush",
         {
            {"M14.622 17.897 l-10.68-2.913 M18.376 2.622a1 1 0 1 1 3.002 3.002L17.36 9.643a.5.5 0 0 0 0 .707l.944.944a2.41 2.41 0 0 1 0 3.408l-.944.944a.5.5 0 0 1-.707 0L8.354 7.348a.5.5 0 0 1 0-.707l.944-.944a2.41 2.41 0 0 1 3.408 0l.944.944a.5.5 0 0 0 .707 0z M9 8c-1.804 2.71-3.97 3.46-6.583 3.948a.507.507 0 0 0-.302.819l7.32 8.883a1 1 0 0 0 1.185.204C12.735 20.405 16 16.792 16 15",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"folder",
         {
            {"M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"folder-download",
         {
            {"M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z M12 10v6 M15 13 l-3 3-3-3",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"key",
         {
            {"M2.586 17.414A2 2 0 0 0 2 18.828V21a1 1 0 0 0 1 1h3a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h1a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h.172a2 2 0 0 0 1.414-.586l.814-.814a6.5 6.5 0 1 0-4-4z M16 7.5A0.5 0.5 0 1 0 17 7.5A0.5 0.5 0 1 0 16 7.5Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"wifi",
         {
            {"M12 20h.01 M2 8.82a15 15 0 0 1 20 0 M5 12.859a10 10 0 0 1 14 0 M8.5 16.429a5 5 0 0 1 7 0",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"battery",
         {
            {"M15 7h1a2 2 0 0 1 2 2v6a2 2 0 0 1-2 2h-2 M6 7H4a2 2 0 0 0-2 2v6a2 2 0 0 0 2 2h1 M11 7 l-3 5h4l-3 5 M22 11L22 13",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"globe",
         {
            {"M2 12A10 10 0 1 0 22 12A10 10 0 1 0 2 12Z M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20 M2 12h20",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"languages",
         {
            {"M5 8 l6 6 M4 14 l6-6 2-3 M2 5h12 M7 2h1 M22 22 l-5-10-5 10 M14 18h6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"file-audio",
         {
            {"M17.5 22h.5a2 2 0 0 0 2-2V7l-5-5H6a2 2 0 0 0-2 2v3 M14 2v4a2 2 0 0 0 2 2h4 M2 19a2 2 0 1 1 4 0v1a2 2 0 1 1-4 0v-4a6 6 0 0 1 12 0v4a2 2 0 1 1-4 0v-1a2 2 0 1 1 4 0",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"refresh",
         {
            {"M3 12a9 9 0 0 1 9-9 9.75 9.75 0 0 1 6.74 2.74L21 8 M21 3v5h-5 M21 12a9 9 0 0 1-9 9 9.75 9.75 0 0 1-6.74-2.74L3 16 M8 16H3v5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"reset",
         {
            {"M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8 M3 3v5h5",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"database",
         {
            {"M3 5A9 3 0 1 0 21 5A9 3 0 1 0 3 5Z M3 5V19A9 3 0 0 0 21 19V5 M3 12A9 3 0 0 0 21 12",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"gauge",
         {
            {"M12 14 l4-4 M3.34 19a10 10 0 1 1 17.32 0",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"waveform",
         {
            {"M2 13a2 2 0 0 0 2-2V7a2 2 0 0 1 4 0v13a2 2 0 0 0 4 0V4a2 2 0 0 1 4 0v13a2 2 0 0 0 4 0v-4a2 2 0 0 1 2-2",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"infinity",
         {
            {"M6 16c5 0 7-8 12-8a4 4 0 0 1 0 8c-5 0-7-8-12-8a4 4 0 1 0 0 8",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"gamepad",
         {
            {"M6 11L10 11 M8 9L8 13 M15 12L15.01 12 M18 10L18.01 10 M17.32 5H6.68a4 4 0 0 0-3.978 3.59c-.006.052-.01.101-.017.152C2.604 9.416 2 14.456 2 16a3 3 0 0 0 3 3c1 0 1.5-.5 2-1l1.414-1.414A2 2 0 0 1 9.828 16h4.344a2 2 0 0 1 1.414.586L17 18c.5.5 1 1 2 1a3 3 0 0 0 3-3c0-1.545-.604-6.584-.685-7.258-.007-.05-.011-.1-.017-.151A4 4 0 0 0 17.32 5z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"layout",
         {
            {"M4 3H20A1 1 0 0 1 21 4V9A1 1 0 0 1 20 10H4A1 1 0 0 1 3 9V4A1 1 0 0 1 4 3Z M4 14H11A1 1 0 0 1 12 15V20A1 1 0 0 1 11 21H4A1 1 0 0 1 3 20V15A1 1 0 0 1 4 14Z M17 14H20A1 1 0 0 1 21 15V20A1 1 0 0 1 20 21H17A1 1 0 0 1 16 20V15A1 1 0 0 1 17 14Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"timer",
         {
            {"M10 2L14 2 M12 14L15 11 M4 14A8 8 0 1 0 20 14A8 8 0 1 0 4 14Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"server",
         {
            {"M4 2H20A2 2 0 0 1 22 4V8A2 2 0 0 1 20 10H4A2 2 0 0 1 2 8V4A2 2 0 0 1 4 2Z M4 14H20A2 2 0 0 1 22 16V20A2 2 0 0 1 20 22H4A2 2 0 0 1 2 20V16A2 2 0 0 1 4 14Z M6 6L6.01 6 M6 18L6.01 18",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"monitor-play",
         {
            {"M10 7.75a.75.75 0 0 1 1.142-.638l3.664 2.249a.75.75 0 0 1 0 1.278l-3.664 2.25a.75.75 0 0 1-1.142-.64z M12 17v4 M8 21h8 M4 3H20A2 2 0 0 1 22 5V15A2 2 0 0 1 20 17H4A2 2 0 0 1 2 15V5A2 2 0 0 1 4 3Z",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"scroll",
         {
            {"M15 12h-5 M15 8h-5 M19 17V5a2 2 0 0 0-2-2H4 M8 21h12a2 2 0 0 0 2-2v-1a1 1 0 0 0-1-1H11a1 1 0 0 0-1 1v1a2 2 0 1 1-4 0V5a2 2 0 1 0-4 0v2a1 1 0 0 0 1 1h3",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"plug",
         {
            {"M9 3V8 M15 3V8 M6 8H18V11A6 6 0 0 1 6 11Z M12 17V21",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"lyrics",
         {
            {"M4 6H20 M4 11H14 M4 16H18 M4 21H11",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"picture",
         {
            {"M4 5H20V19H4Z M4 16L9 11L13 15L16 12L20 16 M15.5 9H15.51",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
        {"window-close",
         {
            {"M5 3H19A2 2 0 0 1 21 5V19A2 2 0 0 1 19 21H5A2 2 0 0 1 3 19V5A2 2 0 0 1 5 3Z M15 9 l-6 6 M9 9 l6 6",
             IconPaint::None, {}, IconPaint::Current, {}, 1.6, false, Qt::RoundCap, Qt::RoundJoin},
         }},
    };
    return entries;
}

} // namespace lmp::ui::icondata
