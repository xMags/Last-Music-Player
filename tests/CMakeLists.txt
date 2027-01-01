# lmp_add_test(<name> SOURCES <files...> [LIBS <targets...>])
# Builds one Qt Test executable and registers it with CTest.
function(lmp_add_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBS" ${ARGN})
    qt_add_executable(${name} ${ARG_SOURCES})
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARG_LIBS})
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests"
        FOLDER "tests")
    if(ARG_LIBS MATCHES "lmp_")
        target_sources(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/support/EnglishTexts.cpp")
    endif()
    lmp_enable_strict_warnings(${name})
    # Every test links the static core and UI libraries, so a full Debug PDB
    # copies their whole debug info into each test (about 1 GB per test).
    # FASTLINK PDBs reference the object files' debug info in the build tree
    # instead; debugging a test still works while that build tree exists.
    # Incremental linking is off as well: its .ilk databases cost about 35 MB
    # per test, and a change to those libraries relinks every test in full.
    if(MSVC)
        target_link_options(${name} PRIVATE
            "$<$<CONFIG:Debug>:/DEBUG:FASTLINK>"
            "$<$<CONFIG:Debug>:/INCREMENTAL:NO>")
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

lmp_add_test(tst_app_identity
    SOURCES core/tst_app_identity.cpp
    LIBS lmp_core)

lmp_add_test(tst_private_config
    SOURCES core/tst_private_config.cpp
    LIBS lmp_core)

lmp_add_test(tst_theme
    SOURCES ui/tst_theme.cpp
    LIBS lmp_ui)

lmp_add_test(tst_motion
    SOURCES ui/tst_motion.cpp
    LIBS lmp_ui)

lmp_add_test(tst_fonts
    SOURCES ui/tst_fonts.cpp
    LIBS lmp_ui)

lmp_add_test(tst_icon_set
    SOURCES ui/tst_icon_set.cpp
    LIBS lmp_ui Qt6::Svg)

lmp_add_test(tst_toast_queue
    SOURCES ui/tst_toast_queue.cpp
    LIBS lmp_ui)

lmp_add_test(tst_menu_item_list_model
    SOURCES ui/tst_menu_item_list_model.cpp
    LIBS lmp_ui)

lmp_add_test(tst_artwork_placeholder
    SOURCES core/tst_artwork_placeholder.cpp
    LIBS lmp_core)

lmp_add_test(tst_windows_single_instance
    SOURCES platform/tst_windows_single_instance.cpp
    LIBS lmp_platform_windows)

lmp_add_test(tst_windows_start_menu_entry
    SOURCES platform/tst_windows_start_menu_entry.cpp
    LIBS lmp_platform_windows ole32)

lmp_add_test(tst_windows_window_placement
    SOURCES platform/tst_windows_window_placement.cpp
    LIBS lmp_platform_windows)

lmp_add_test(tst_navigator
    SOURCES ui/tst_navigator.cpp
    LIBS lmp_ui)

lmp_add_test(tst_shell_layout
    SOURCES ui/tst_shell_layout.cpp
    LIBS lmp_ui)

lmp_add_test(tst_effect_ownership
    SOURCES ui/tst_effect_ownership.cpp
    LIBS lmp_ui Qt6::Quick)

lmp_add_test(tst_sleep_timer_button
    SOURCES ui/tst_sleep_timer_button.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_volume_button
    SOURCES ui/tst_volume_button.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_player_bar_view_model
    SOURCES ui/tst_player_bar_view_model.cpp core/FakeConnectSocket.h core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_ui)

lmp_add_test(tst_fullscreen_player_view_model
    SOURCES ui/tst_fullscreen_player_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_broadcast_pages
    SOURCES ui/tst_broadcast_pages.cpp core/FakeConnectSocket.h core/PlayerFixture.h core/FakeAudioPlayer.h core/InlineDatabaseReadRunner.h core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_podcast_pages
    SOURCES ui/tst_podcast_pages.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_lyrics_view_model
    SOURCES ui/tst_lyrics_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_queue_list_model
    SOURCES ui/tst_queue_list_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_queue_rail_view_model
    SOURCES ui/tst_queue_rail_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_ui)

lmp_add_test(tst_queue_list
    SOURCES ui/tst_queue_list.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_play_history_view_model
    SOURCES ui/tst_play_history_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_ui)

lmp_add_test(tst_playback_notice_toasts
    SOURCES ui/tst_playback_notice_toasts.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_ui)

lmp_add_test(tst_queue_row_drag
    SOURCES ui/tst_queue_row_drag.cpp
    LIBS lmp_ui)

lmp_add_test(tst_ambient_accent_sampler
    SOURCES ui/tst_ambient_accent_sampler.cpp core/ArtworkFixtures.h core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_artwork_accent
    SOURCES core/tst_artwork_accent.cpp
    LIBS lmp_core)

lmp_add_test(tst_result
    SOURCES core/tst_result.cpp
    LIBS lmp_core)

lmp_add_test(tst_request_scope
    SOURCES core/tst_request_scope.cpp
    LIBS lmp_core)

lmp_add_test(tst_app_paths
    SOURCES core/tst_app_paths.cpp
    LIBS lmp_core)

lmp_add_test(tst_strict_utf8
    SOURCES core/tst_strict_utf8.cpp
    LIBS lmp_core)

lmp_add_test(tst_player_random_use
    SOURCES core/tst_player_random_use.cpp core/PlayerFixture.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_download_random_use
    SOURCES core/tst_download_random_use.cpp
    LIBS lmp_core)

lmp_add_test(tst_settings_store
    SOURCES core/tst_settings_store.cpp
    LIBS lmp_core)

lmp_add_test(tst_remote_url_policy
    SOURCES core/tst_remote_url_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_track
    SOURCES core/tst_track.cpp
    LIBS lmp_core)

lmp_add_test(tst_database_open
    SOURCES core/tst_database_open.cpp
    LIBS lmp_core)

lmp_add_test(tst_schema
    SOURCES core/tst_schema.cpp
    LIBS lmp_core)

lmp_add_test(tst_provider_url_credential
    SOURCES core/tst_provider_url_credential.cpp
    LIBS lmp_core)

lmp_add_test(tst_library_grouping_sql
    SOURCES core/tst_library_grouping_sql.cpp
    LIBS lmp_core)

lmp_add_test(tst_track_repository
    SOURCES core/tst_track_repository.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_collection_repository
    SOURCES core/tst_collection_repository.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_library_queries
    SOURCES core/tst_library_queries.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_account_repository
    SOURCES core/tst_account_repository.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_account_data_lifecycle
    SOURCES core/tst_account_data_lifecycle.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_followed_artists
    SOURCES core/tst_followed_artists.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_account_outbox_repository
    SOURCES core/tst_account_outbox_repository.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_account_outbox_migration
    SOURCES core/tst_account_outbox_migration.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_account_track_json
    SOURCES core/tst_account_track_json.cpp
    LIBS lmp_core)

lmp_add_test(tst_artwork_url
    SOURCES core/tst_artwork_url.cpp
    LIBS lmp_core)

lmp_add_test(tst_inline_profile_image
    SOURCES core/tst_inline_profile_image.cpp
    LIBS lmp_core)

lmp_add_test(tst_artist_identity
    SOURCES core/tst_artist_identity.cpp
    LIBS lmp_core)

lmp_add_test(tst_secret_store
    SOURCES core/tst_secret_store.cpp core/FakeCredentialStore.h
    LIBS lmp_core)

lmp_add_test(tst_windows_credential_store
    SOURCES platform/tst_windows_credential_store.cpp
    LIBS lmp_platform_windows advapi32)

lmp_add_test(tst_json
    SOURCES core/tst_json.cpp
    LIBS lmp_core)

lmp_add_test(tst_http_client
    SOURCES core/tst_http_client.cpp
    LIBS lmp_core)

lmp_add_test(tst_track_search_policy
    SOURCES core/tst_track_search_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_detail_sort_policy
    SOURCES core/tst_detail_sort_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_audio_quality
    SOURCES core/tst_audio_quality.cpp
    LIBS lmp_core)

lmp_add_test(tst_browse_grouping_policy
    SOURCES core/tst_browse_grouping_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_playlist_suggestion_policy
    SOURCES core/tst_playlist_suggestion_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_recent_searches
    SOURCES core/tst_recent_searches.cpp
    LIBS lmp_core)

lmp_add_test(tst_search_suggestions
    SOURCES core/tst_search_suggestions.cpp
    LIBS lmp_core)

lmp_add_test(tst_user_data_operation_gate
    SOURCES core/tst_user_data_operation_gate.cpp
    LIBS lmp_core)

lmp_add_test(tst_embedded_artwork
    SOURCES core/tst_embedded_artwork.cpp core/ArtworkFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_resume_position_policy
    SOURCES core/tst_resume_position_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_playback_history_qualifier
    SOURCES core/tst_playback_history_qualifier.cpp
    LIBS lmp_core)

lmp_add_test(tst_download_policy
    SOURCES core/tst_download_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_played_when
    SOURCES core/tst_played_when.cpp
    LIBS lmp_core)

lmp_add_test(tst_offline_collections
    SOURCES core/tst_offline_collections.cpp
    LIBS lmp_core)

lmp_add_test(tst_auto_sync_policy
    SOURCES core/tst_auto_sync_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_queue_engine
    SOURCES core/tst_queue_engine.cpp
    LIBS lmp_core)

lmp_add_test(tst_player_controller
    SOURCES core/tst_player_controller.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_player_preferences
    SOURCES core/tst_player_preferences.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_player_controller_recovery
    SOURCES core/tst_player_controller_recovery.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_windows_audio_player
    SOURCES platform/tst_windows_audio_player.cpp
    LIBS lmp_platform_windows)

lmp_add_test(tst_windows_loudness_reader
    SOURCES platform/tst_windows_loudness_reader.cpp
    LIBS lmp_platform_windows)

lmp_add_test(tst_sound_file
    SOURCES core/tst_sound_file.cpp
    LIBS lmp_core lmp_ffmpeg)

lmp_add_test(tst_loudness_meter
    SOURCES core/tst_loudness_meter.cpp
    LIBS lmp_core)

lmp_add_test(tst_even_volume
    SOURCES core/tst_even_volume.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_podcast_speed
    SOURCES core/tst_podcast_speed.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_playback_state_file
    SOURCES core/tst_playback_state_file.cpp
    LIBS lmp_core)

lmp_add_test(tst_resume_position_tracker
    SOURCES core/tst_resume_position_tracker.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_playback_state_persistence
    SOURCES core/tst_playback_state_persistence.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_media_controls_throttle
    SOURCES core/tst_media_controls_throttle.cpp core/FakePlaybackClock.h
    LIBS lmp_core)

lmp_add_test(tst_media_controls_bridge
    SOURCES core/tst_media_controls_bridge.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_playback_key_guard
    SOURCES ui/tst_playback_key_guard.cpp
    LIBS lmp_ui)

lmp_add_test(tst_account_url_policy
    SOURCES core/tst_account_url_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_pkce
    SOURCES core/tst_pkce.cpp
    LIBS lmp_core)

lmp_add_test(tst_loopback_request
    SOURCES core/tst_loopback_request.cpp
    LIBS lmp_core)

lmp_add_test(tst_loopback_callback
    SOURCES core/tst_loopback_callback.cpp
    LIBS lmp_core)

lmp_add_test(tst_retry_after
    SOURCES core/tst_retry_after.cpp
    LIBS lmp_core)

lmp_add_test(tst_user_messages
    SOURCES core/tst_user_messages.cpp
    LIBS lmp_core)

lmp_add_test(tst_external_link_policy
    SOURCES core/tst_external_link_policy.cpp
    LIBS lmp_core)

lmp_add_test(tst_account_client
    SOURCES core/tst_account_client.cpp core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_account_session_restore
    SOURCES core/tst_account_session_restore.cpp core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_account_session_sign_in
    SOURCES core/tst_account_session_sign_in.cpp core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_song_list
    SOURCES core/tst_song_list.cpp core/SongListFixture.h
    LIBS lmp_core)

lmp_add_test(tst_melometa_client
    SOURCES core/tst_melometa_client.cpp core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_melometa_search
    SOURCES core/tst_melometa_search.cpp core/FakeHttpTransport.h core/SongListFixture.h
    LIBS lmp_core)

lmp_add_test(tst_melometa_pages
    SOURCES core/tst_melometa_pages.cpp core/FakeHttpTransport.h core/SongListFixture.h
    LIBS lmp_core)

lmp_add_test(tst_melometa_albums
    SOURCES core/tst_melometa_albums.cpp core/FakeHttpTransport.h core/SongListFixture.h
    LIBS lmp_core)

lmp_add_test(tst_found_details
    SOURCES core/tst_found_details.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_saved_stations
    SOURCES core/tst_saved_stations.cpp core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_podcasts
    SOURCES core/tst_podcasts.cpp core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_missing_details_finder
    SOURCES core/tst_missing_details_finder.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_songwriters
    SOURCES core/tst_songwriters.cpp core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_pronunciation
    SOURCES core/tst_pronunciation.cpp
    LIBS lmp_core)

lmp_add_test(tst_lyrics_notes_view_model
    SOURCES ui/tst_lyrics_notes_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_melometa_lyrics
    SOURCES core/tst_melometa_lyrics.cpp core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_similar_songs
    SOURCES core/tst_similar_songs.cpp core/FakeHttpTransport.h core/SongListFixture.h
    LIBS lmp_core)

lmp_add_test(tst_home_country
    SOURCES core/tst_home_country.cpp core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_daily_lists
    SOURCES core/tst_daily_lists.cpp core/DailyListsFixture.h
    LIBS lmp_core)

lmp_add_test(tst_lists_index
    SOURCES core/tst_lists_index.cpp
    LIBS lmp_core)

lmp_add_test(tst_lists_download
    SOURCES core/tst_lists_download.cpp core/DailyListsFixture.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/SongListFixture.h
    LIBS lmp_core)

lmp_add_test(tst_paced_transport
    SOURCES core/tst_paced_transport.cpp core/FakeHttpTransport.h core/FakePlaybackClock.h
    LIBS lmp_core)

lmp_add_test(tst_addon_songs
    SOURCES core/tst_addon_songs.cpp
    LIBS lmp_core)

lmp_add_test(tst_addon_playback
    SOURCES core/tst_addon_playback.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_addon_home
    SOURCES core/tst_addon_home.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_addon_answers
    SOURCES core/tst_addon_answers.cpp
    LIBS lmp_core)

lmp_add_test(tst_station_sound
    SOURCES core/tst_station_sound.cpp
    LIBS lmp_core)

lmp_add_test(tst_addon_sources
    SOURCES core/tst_addon_sources.cpp core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_home_lists
    SOURCES core/tst_home_lists.cpp core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_song_skipper
    SOURCES core/tst_song_skipper.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_broadcast_pieces
    SOURCES core/tst_broadcast_pieces.cpp
    LIBS lmp_core)

lmp_add_test(tst_broadcast_reader
    SOURCES core/tst_broadcast_reader.cpp
    LIBS lmp_core)

lmp_add_test(tst_song_on_air
    SOURCES core/tst_song_on_air.cpp
    LIBS lmp_core)

lmp_add_test(tst_radiometa
    SOURCES core/tst_radiometa.cpp core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_radiometa_beside_sources
    SOURCES core/tst_radiometa_beside_sources.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_sound_frame_splitter
    SOURCES core/tst_sound_frame_splitter.cpp
    LIBS lmp_core)

lmp_add_test(tst_station_playback
    SOURCES core/tst_station_playback.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_personal_rows
    SOURCES core/tst_personal_rows.cpp core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_addon_adding
    SOURCES core/tst_addon_adding.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_addon_status
    SOURCES core/tst_addon_status.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_capabilities
    SOURCES core/tst_capabilities.cpp
    LIBS lmp_core)

lmp_add_test(tst_mode_service
    SOURCES core/tst_mode_service.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_music_services
    SOURCES core/tst_music_services.cpp core/FakeHttpTransport.h
    LIBS lmp_core)
lmp_add_test(tst_music_services_live
    SOURCES core/tst_music_services_live.cpp
    LIBS lmp_platform_windows)
lmp_add_test(tst_account_server
    SOURCES core/tst_account_server.cpp core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h
    LIBS lmp_core)

lmp_add_test(tst_appearance_settings
    SOURCES core/tst_appearance_settings.cpp
    LIBS lmp_core)

lmp_add_test(tst_preference_defaults
    SOURCES core/tst_preference_defaults.cpp
    LIBS lmp_core)

lmp_add_test(tst_settings_view_model
    SOURCES ui/tst_settings_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_theme_settings_binding
    SOURCES ui/tst_theme_settings_binding.cpp
    LIBS lmp_ui)

lmp_add_test(tst_source_mode_view_model
    SOURCES ui/tst_source_mode_view_model.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_addons_view_model
    SOURCES ui/tst_addons_view_model.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_profile_identity
    SOURCES core/tst_profile_identity.cpp
    LIBS lmp_core)

lmp_add_test(tst_profile_view_model
    SOURCES ui/tst_profile_view_model.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_missing_files
    SOURCES core/tst_missing_files.cpp
    LIBS lmp_core)
lmp_add_test(tst_library_scanner
    SOURCES core/tst_library_scanner.cpp core/FakeTagReader.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_library_settings_view_model
    SOURCES ui/tst_library_settings_view_model.cpp core/FakeTagReader.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_display_title
    SOURCES core/tst_display_title.cpp
    LIBS lmp_core)

lmp_add_test(tst_track_list_model
    SOURCES ui/tst_track_list_model.cpp
    LIBS lmp_ui)

lmp_add_test(tst_same_song
    SOURCES core/tst_same_song.cpp
    LIBS lmp_core)

lmp_add_test(tst_short_song_name
    SOURCES core/tst_short_song_name.cpp
    LIBS lmp_core)

lmp_add_test(tst_track_actions
    SOURCES core/tst_track_actions.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_track_menu_builder
    SOURCES ui/tst_track_menu_builder.cpp
    LIBS lmp_ui)

lmp_add_test(tst_library_view_model
    SOURCES ui/tst_library_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/FakeTagReader.h
    LIBS lmp_ui)

lmp_add_test(tst_offline_view_model
    SOURCES ui/tst_offline_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/InlineDatabaseReadRunner.h
    LIBS lmp_ui)

lmp_add_test(tst_collection_view_model
    SOURCES ui/tst_collection_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_library_artist_view_model
    SOURCES ui/tst_library_artist_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_sidebar_view_model
    SOURCES ui/tst_sidebar_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/InlineDatabaseReadRunner.h
    LIBS lmp_ui)

lmp_add_test(tst_collection_editor
    SOURCES ui/tst_collection_editor.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/InlineDatabaseReadRunner.h
    LIBS lmp_ui)

lmp_add_test(tst_home_mix_builder
    SOURCES core/tst_home_mix_builder.cpp
    LIBS lmp_core)

lmp_add_test(tst_home_view_model
    SOURCES ui/tst_home_view_model.cpp core/CatalogFixtures.h core/DailyListsFixture.h core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/FakeTagReader.h
    LIBS lmp_ui)

lmp_add_test(tst_search_view_model
    SOURCES ui/tst_search_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_search_box_view_model
    SOURCES ui/tst_search_box_view_model.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_user_data_cleanup
    SOURCES core/tst_user_data_cleanup.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/FakeTagReader.h
    LIBS lmp_core)

lmp_add_test(tst_track_keys
    SOURCES core/tst_track_keys.cpp
    LIBS lmp_core)

lmp_add_test(tst_remote_track_json
    SOURCES core/tst_remote_track_json.cpp
    LIBS lmp_core)

lmp_add_test(tst_account_music_contract
    SOURCES core/tst_account_music_contract.cpp
    LIBS lmp_core)

lmp_add_test(tst_account_music_calls
    SOURCES core/tst_account_music_calls.cpp
    LIBS lmp_core)

lmp_add_test(tst_account_playback
    SOURCES core/tst_account_playback.cpp
    LIBS lmp_core)

lmp_add_test(tst_artwork_service
    SOURCES core/tst_artwork_service.cpp
    LIBS lmp_core)

lmp_add_test(tst_artwork_disk_cache
    SOURCES core/tst_artwork_disk_cache.cpp
    LIBS lmp_core)

lmp_add_test(tst_artwork_image_provider
    SOURCES ui/tst_artwork_image_provider.cpp core/ModeServiceFixture.h core/FakePlaybackClock.h
    LIBS lmp_ui)

lmp_add_test(tst_music_sync_service
    SOURCES core/tst_music_sync_service.cpp core/ModeServiceFixture.h core/FakePlaybackClock.h
    LIBS lmp_core)

lmp_add_test(tst_catalog_page_view_model
    SOURCES ui/tst_catalog_page_view_model.cpp core/CatalogFixtures.h core/ModeServiceFixture.h core/FakePlaybackClock.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/PlayerFixture.h core/FakeAudioPlayer.h
    LIBS lmp_ui)

lmp_add_test(tst_catalog_artist_view_model
    SOURCES ui/tst_catalog_artist_view_model.cpp core/CatalogFixtures.h core/ModeServiceFixture.h core/FakePlaybackClock.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h core/PlayerFixture.h core/FakeAudioPlayer.h
    LIBS lmp_ui)

lmp_add_test(tst_welcome_view_model
    SOURCES ui/tst_welcome_view_model.cpp core/ModeServiceFixture.h core/FakePlaybackClock.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_account_library_editor
    SOURCES core/tst_account_library_editor.cpp core/ModeServiceFixture.h core/FakePlaybackClock.h
    LIBS lmp_core)

lmp_add_test(tst_account_library_random_use
    SOURCES core/tst_account_library_random_use.cpp core/FakeMusicService.h core/ModeServiceFixture.h
            core/FakePlaybackClock.h
    LIBS lmp_core)

lmp_add_test(tst_account_artists
    SOURCES ui/tst_account_artists.cpp core/ModeServiceFixture.h
    LIBS lmp_ui)

lmp_add_test(tst_account_sign_out
    SOURCES core/tst_account_sign_out.cpp core/AccountSessionFixture.h
    LIBS lmp_core)

lmp_add_test(tst_welcome_model
    SOURCES core/tst_welcome_model.cpp
    LIBS lmp_core)

lmp_add_test(tst_catalog_parser
    SOURCES core/tst_catalog_parser.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_catalog_detail
    SOURCES core/tst_catalog_detail.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_catalog_paging
    SOURCES core/tst_catalog_paging.cpp
    LIBS lmp_core)

lmp_add_test(tst_genre_chart
    SOURCES core/tst_genre_chart.cpp
    LIBS lmp_core)

lmp_add_test(tst_service_broadcasts
    SOURCES core/tst_service_broadcasts.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_catalog_service
    SOURCES core/tst_catalog_service.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_content_languages
    SOURCES core/tst_content_languages.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_served_home
    SOURCES core/tst_served_home.cpp
    LIBS lmp_core)

lmp_add_test(tst_home_model
    SOURCES core/tst_home_model.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_more_by_artist
    SOURCES ui/tst_more_by_artist.cpp core/AddonsFixture.h core/CatalogFixtures.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_more_like_this
    SOURCES ui/tst_more_like_this.cpp core/CatalogFixtures.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui)

lmp_add_test(tst_catalog_routes
    SOURCES ui/tst_catalog_routes.cpp
    LIBS lmp_ui)

lmp_add_test(tst_word_timing
    SOURCES core/tst_word_timing.cpp
    LIBS lmp_core)

lmp_add_test(tst_lyrics_service
    SOURCES core/tst_lyrics_service.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_autoplay_service
    SOURCES core/tst_autoplay_service.cpp
    LIBS lmp_core)

lmp_add_test(tst_album_link
    SOURCES core/tst_album_link.cpp
    LIBS lmp_core)

lmp_add_test(tst_share_links
    SOURCES core/tst_share_links.cpp core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_remote_music_service
    SOURCES core/tst_remote_music_service.cpp core/ModeServiceFixture.h
    LIBS lmp_core)

lmp_add_test(tst_link_import
    SOURCES core/tst_link_import.cpp core/ModeServiceFixture.h core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_retired_api_key
    SOURCES core/tst_retired_api_key.cpp core/FakeCredentialStore.h
    LIBS lmp_core)

lmp_add_test(tst_stream_extension
    SOURCES core/tst_stream_extension.cpp
    LIBS lmp_core)

lmp_add_test(tst_saved_albums
    SOURCES core/tst_saved_albums.cpp core/ModeServiceFixture.h core/CatalogFixtures.h
    LIBS lmp_core)

lmp_add_test(tst_download_manager
    SOURCES core/tst_download_manager.cpp
    LIBS lmp_core)

lmp_add_test(tst_song_file_extras
    SOURCES core/tst_song_file_extras.cpp
    LIBS lmp_core lmp_taglib)

lmp_add_test(tst_audio_output_view_model
    SOURCES ui/tst_audio_output_view_model.cpp core/FakeAudioPlayer.h
    LIBS lmp_ui)

lmp_add_test(tst_presence_protocol
    SOURCES core/tst_presence_protocol.cpp
    LIBS lmp_core)

lmp_add_test(tst_presence_card
    SOURCES core/tst_presence_card.cpp
    LIBS lmp_core)

lmp_add_test(tst_connect_protocol
    SOURCES core/tst_connect_protocol.cpp
    LIBS lmp_core)

lmp_add_test(tst_connect_client
    SOURCES core/tst_connect_client.cpp core/FakeConnectSocket.h core/FakePlaybackClock.h
    LIBS lmp_core)

lmp_add_test(tst_connect_sync
    SOURCES core/tst_connect_sync.cpp core/FakeConnectSocket.h core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_connect_random_use
    SOURCES core/tst_connect_random_use.cpp core/FakeConnectServer.h core/FakeConnectSocket.h core/SlowAudioPlayer.h core/PlayerFixture.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_cast
    SOURCES core/tst_cast.cpp
    LIBS lmp_core)

lmp_add_test(tst_player_sink
    SOURCES core/tst_player_sink.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_history_import
    SOURCES core/tst_history_import.cpp
    LIBS lmp_core)

lmp_add_test(tst_app_language
    SOURCES core/tst_app_language.cpp
    LIBS lmp_core)

lmp_add_test(tst_translations
    SOURCES core/tst_translations.cpp
    LIBS lmp_core)
target_compile_definitions(tst_translations PRIVATE LMP_TRANSLATIONS_FOLDER="${CMAKE_SOURCE_DIR}/translations")

lmp_add_test(tst_app_language_view_model
    SOURCES ui/tst_app_language_view_model.cpp
    LIBS lmp_ui)

lmp_add_test(tst_equalizer_view_model
    SOURCES ui/tst_equalizer_view_model.cpp
    LIBS lmp_ui)

lmp_add_test(tst_cover_flight
    SOURCES ui/tst_cover_flight.cpp
    LIBS lmp_ui)

lmp_add_test(tst_page_cascade
    SOURCES ui/tst_page_cascade.cpp
    LIBS lmp_ui)

lmp_add_test(tst_ambient_motion
    SOURCES ui/tst_ambient_motion.cpp
    LIBS lmp_ui)

lmp_add_test(tst_motion_effects
    SOURCES ui/tst_motion_effects.cpp
    LIBS lmp_ui)

lmp_add_test(tst_focus_place
    SOURCES ui/tst_focus_place.cpp
    LIBS lmp_ui)

lmp_add_test(tst_keyed_list_model
    SOURCES ui/tst_keyed_list_model.cpp
    LIBS lmp_ui)

lmp_add_test(tst_cover_wash
    SOURCES ui/tst_cover_wash.cpp
    LIBS lmp_ui)

lmp_add_test(tst_page_look
    SOURCES ui/tst_page_look.cpp
    LIBS lmp_ui)

lmp_add_test(tst_cover_shades
    SOURCES ui/tst_cover_shades.cpp
    LIBS lmp_ui)

lmp_add_test(tst_cover_resize
    SOURCES ui/tst_cover_resize.cpp
    LIBS lmp_ui)

lmp_add_test(tst_staged_build
    SOURCES ui/tst_staged_build.cpp
    LIBS lmp_ui)

lmp_add_test(tst_art_tile
    SOURCES ui/tst_art_tile.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_dense_screen_pictures
    SOURCES ui/tst_dense_screen_pictures.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_brand_mark
    SOURCES ui/tst_brand_mark.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_stall_rule
    SOURCES core/tst_stall_rule.cpp
    LIBS lmp_core)

lmp_add_test(tst_database_reader
    SOURCES core/tst_database_reader.cpp core/TempLibrary.h
    LIBS lmp_core)

lmp_add_test(tst_placeholder_art
    SOURCES ui/tst_placeholder_art.cpp
    LIBS lmp_ui)

lmp_add_test(tst_station_art
    SOURCES ui/tst_station_art.cpp
    LIBS lmp_ui)

lmp_add_test(tst_station_stops
    SOURCES ui/tst_station_stops.cpp
    LIBS lmp_ui)

lmp_add_test(tst_backdrop_blur
    SOURCES ui/tst_backdrop_blur.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_card_hover
    SOURCES ui/tst_card_hover.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_window_chrome_view_model
    SOURCES ui/tst_window_chrome_view_model.cpp
    LIBS lmp_ui)

lmp_add_test(tst_app_text
    SOURCES ui/tst_app_text.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_card_grid
    SOURCES ui/tst_card_grid.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_card_rows
    SOURCES ui/tst_card_rows.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_tile_grid
    SOURCES ui/tst_tile_grid.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_mood_scene
    SOURCES ui/tst_mood_scene.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_page_slot
    SOURCES ui/tst_page_slot.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_library_controls
    SOURCES ui/tst_library_controls.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_page_bar
    SOURCES ui/tst_page_bar.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_settings_back_key
    SOURCES ui/tst_settings_back_key.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_action_menu
    SOURCES ui/tst_action_menu.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_track_list_view
    SOURCES ui/tst_track_list_view.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_wheel_scroll
    SOURCES ui/tst_wheel_scroll.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_audio_quality_ui
    SOURCES ui/tst_audio_quality_ui.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_country_picker
    SOURCES ui/tst_country_picker.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_accessible_controls
    SOURCES ui/tst_accessible_controls.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_addons_page
    SOURCES ui/tst_addons_page.cpp core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_settings_search
    SOURCES ui/tst_settings_search.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_welcome_flow
    SOURCES ui/tst_welcome_flow.cpp core/CatalogFixtures.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_accounts_topic
    SOURCES ui/tst_accounts_topic.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_stations_page
    SOURCES ui/tst_stations_page.cpp ui/FakeWindowChrome.h ui/StationsFixture.h core/AddonsFixture.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/FakePlaybackClock.h core/PlayerFixture.h core/FakeAudioPlayer.h core/InlineDatabaseReadRunner.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_dialogs
    SOURCES ui/tst_dialogs.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_card_menus
    SOURCES ui/tst_card_menus.cpp core/PlayerFixture.h core/FakeAudioPlayer.h core/FakePlaybackClock.h core/CatalogFixtures.h core/ModeServiceFixture.h core/AccountSessionFixture.h core/FakeCredentialStore.h core/FakeHttpTransport.h core/TempLibrary.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_right_to_left
    SOURCES ui/tst_right_to_left.cpp ui/FakeWindowChrome.h
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_gliding_text
    SOURCES ui/tst_gliding_text.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_settled_width
    SOURCES ui/tst_settled_width.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_shelf
    SOURCES ui/tst_shelf.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_tool_tip_look
    SOURCES ui/tst_tool_tip_look.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

lmp_add_test(tst_search_field
    SOURCES ui/tst_search_field.cpp
    LIBS lmp_ui lmp_uiplugin Qt6::Quick)

# A manual check, built but not registered with CTest: see tests/manual/userdata_probe.cpp.
qt_add_executable(userdata_probe manual/userdata_probe.cpp)
target_link_libraries(userdata_probe PRIVATE lmp_core)
set_target_properties(userdata_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests"
    FOLDER "tests")
lmp_enable_strict_warnings(userdata_probe)

# Another one: decodes a folder of sound files, see tests/manual/sound_files.cpp.
qt_add_executable(sound_files manual/sound_files.cpp)
target_link_libraries(sound_files PRIVATE lmp_core)
set_target_properties(sound_files PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests"
    FOLDER "tests")
lmp_enable_strict_warnings(sound_files)
