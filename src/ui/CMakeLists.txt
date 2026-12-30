# The single QML module of the application. C++ types registered for QML and
# every QML file belong to this target.
qt_add_library(lmp_ui STATIC)

# Bundled fonts live in assets/ with the other shipped files. The alias gives
# them a short path inside the module's resources (FontLoader reads it).
set_source_files_properties("${CMAKE_SOURCE_DIR}/assets/fonts/MrDeHaviland-Regular.ttf"
    PROPERTIES QT_RESOURCE_ALIAS "fonts/MrDeHaviland-Regular.ttf")
set_source_files_properties("${CMAKE_SOURCE_DIR}/assets/fonts/ArchivoExpanded-Black.ttf"
    PROPERTIES QT_RESOURCE_ALIAS "fonts/ArchivoExpanded-Black.ttf")
set_source_files_properties("${CMAKE_SOURCE_DIR}/assets/fonts/JetBrainsMono-Medium.ttf"
    PROPERTIES QT_RESOURCE_ALIAS "fonts/JetBrainsMono-Medium.ttf")
# The design gallery's sample cover: the application logo.
set_source_files_properties("${CMAKE_SOURCE_DIR}/assets/logo-256.png"
    PROPERTIES QT_RESOURCE_ALIAS "dev/sample-cover.png")
# The account service's mark on the sign-in button (the reference's
# magneto-mark.png).
set_source_files_properties("${CMAKE_SOURCE_DIR}/assets/SignInServiceMark.png"
    PROPERTIES QT_RESOURCE_ALIAS "account/SignInServiceMark.png")

# The Settings page's look and search, shared by all its parts.
set_source_files_properties(qml/settings/SettingsStyle.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# The Addons page's own colours.
set_source_files_properties(qml/addons/AddonsStyle.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/cards/SilkClock.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/controls/LoadingArt.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Whether the app reads from right to left, asked in one place.
set_source_files_properties(qml/shell/Direction.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/shell/PageHeadings.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Every QML file of the module. File names are unique: each is a type name.
set(LMP_UI_QML_FILES
    qml/Main.qml
    qml/cards/Card.qml
    qml/cards/CardFrame.qml
    qml/cards/CardSheen.qml
    qml/motion/CascadeIn.qml
    qml/motion/MotionLayer.qml
    qml/motion/SharedCover.qml
    qml/cards/CountPill.qml
    qml/cards/CardGrid.qml
    qml/cards/CardRows.qml
    qml/cards/EmptyState.qml
    qml/cards/ErrorState.qml
    qml/cards/LinkButton.qml
    qml/cards/MixCard.qml
    qml/cards/SeeAllCard.qml
    qml/cards/PictureCard.qml
    qml/cards/LivePicture.qml
    qml/cards/SilkClock.qml
    qml/cards/SilkPicture.qml
    qml/cards/SectionHeader.qml
    qml/cards/Shelf.qml
    qml/cards/ShelfSkeleton.qml
    qml/cards/CatalogShelf.qml
    qml/broadcasts/BroadcastArrival.qml
    qml/broadcasts/BroadcastGrid.qml
    qml/broadcasts/CoverGround.qml
    qml/broadcasts/EpisodeButton.qml
    qml/broadcasts/EpisodeCard.qml
    qml/broadcasts/EpisodeCardsSkeleton.qml
    qml/broadcasts/EpisodeCover.qml
    qml/broadcasts/EpisodeProgress.qml
    qml/broadcasts/EpisodeRow.qml
    qml/broadcasts/EpisodeRowBackground.qml
    qml/broadcasts/EpisodeRowsSkeleton.qml
    qml/broadcasts/EpisodeTitle.qml
    qml/broadcasts/FollowedPodcastsPage.qml
    qml/broadcasts/LeadEpisodeCard.qml
    qml/broadcasts/LeadEpisodes.qml
    qml/broadcasts/NewEpisodesPage.qml
    qml/broadcasts/PodcastCell.qml
    qml/broadcasts/PodcastListHead.qml
    qml/broadcasts/PodcastMenus.qml
    qml/broadcasts/PodcastPage.qml
    qml/broadcasts/PodcastSection.qml
    qml/broadcasts/PodcastTopicPage.qml
    qml/broadcasts/PodcastsHead.qml
    qml/broadcasts/PodcastsPage.qml
    qml/broadcasts/RadioDial.qml
    qml/broadcasts/RadioPlayButton.qml
    qml/broadcasts/RadioStage.qml
    qml/broadcasts/RadioStop.qml
    qml/broadcasts/RadioWaves.qml
    qml/broadcasts/RecentStations.qml
    qml/broadcasts/SideEpisodeCard.qml
    qml/broadcasts/StationTile.qml
    qml/broadcasts/StationsPage.qml
    qml/broadcasts/TopicBand.qml
    qml/broadcasts/WhitePill.qml
    qml/world/AroundTheWorldPage.qml
    qml/world/CountryCard.qml
    qml/world/CountryCardSkeletons.qml
    qml/world/CountryPage.qml
    qml/world/MoodCard.qml
    qml/world/MoodScene.qml
    qml/world/MoodsPage.qml
    qml/world/MusicCategoriesPage.qml
    qml/world/TileGrid.qml
    qml/world/TileSection.qml
    qml/world/TileSkeletons.qml
    qml/world/WorldPageHeader.qml
    qml/world/WorldTopSongs.qml
    qml/cards/ShelfArrow.qml
    qml/controls/AccentSwatch.qml
    qml/controls/ActionMenu.qml
    qml/controls/ActionMenuItem.qml
    qml/controls/AppButton.qml
    qml/controls/AppRectangularShadow.qml
    qml/controls/AppScrollBar.qml
    qml/controls/AppSelect.qml
    qml/controls/CountryPicker.qml
    qml/controls/AppText.qml
    qml/controls/AppSlider.qml
    qml/controls/AppSwitch.qml
    qml/controls/ArtPlaceholder.qml
    qml/controls/ArtTile.qml
    qml/controls/CoverPicture.qml
    qml/controls/CoverWash.qml
    qml/controls/BackdropBlur.qml
    qml/controls/BarGlass.qml
    qml/controls/BackLink.qml
    qml/controls/BoxShadow.qml
    qml/controls/ButtonSurface.qml
    qml/controls/Chip.qml
    qml/controls/CompactEmptyState.qml
    qml/controls/DiagonalGradient.qml
    qml/controls/DownloadMark.qml
    qml/controls/DownloadRing.qml
    qml/controls/ConfirmDialog.qml
    qml/controls/FocusRing.qml
    qml/controls/GlassBox.qml
    qml/controls/GlidingText.qml
    qml/controls/Icon.qml
    qml/controls/IconButton.qml
    qml/controls/IconShapePath.qml
    qml/controls/LoadingArt.qml
    qml/controls/LoadingLight.qml
    qml/controls/LoadingPicture.qml
    qml/controls/PlayButton.qml
    qml/controls/PressRipple.qml
    qml/controls/PromptTextField.qml
    qml/controls/Ripple.qml
    qml/controls/RoundedClip.qml
    qml/controls/SearchField.qml
    qml/controls/SegmentedControl.qml
    qml/controls/Skeleton.qml
    qml/controls/SkeletonCard.qml
    qml/controls/SkeletonGrid.qml
    qml/controls/SkeletonGroup.qml
    qml/controls/SkeletonLine.qml
    qml/controls/SkeletonRow.qml
    qml/controls/SkeletonRowList.qml
    qml/controls/SkeletonRows.qml
    qml/controls/SkeletonSweep.qml
    qml/controls/SliderBubble.qml
    qml/controls/StartPlace.qml
    qml/controls/TextPromptDialog.qml
    qml/controls/Toast.qml
    qml/controls/ToastStack.qml
    qml/controls/ToolTipLook.qml
    qml/controls/WheelScroll.qml
    qml/dev/Gallery.qml
    qml/dev/GalleryArtwork.qml
    qml/dev/GalleryControls.qml
    qml/dev/GalleryIcons.qml
    qml/dev/GalleryLists.qml
    qml/dev/GalleryOverlays.qml
    qml/dev/GalleryPanels.qml
    qml/dev/GallerySection.qml
    qml/dev/GalleryTokens.qml
    qml/home/HeroField.qml
    qml/home/HomeHero.qml
    qml/home/HeroArt.qml
    qml/home/HeroBelowCover.qml
    qml/home/HeroBesideCover.qml
    qml/home/HeroMoreButton.qml
    qml/home/HeroTitle.qml
    qml/home/HomeHeroCard.qml
    qml/home/JumpBackInCard.qml
    qml/home/HomeLeadRow.qml
    qml/home/HeroButton.qml
    qml/catalog/CatalogPage.qml
    qml/catalog/ChartCard.qml
    qml/catalog/ChartsPage.qml
    qml/home/HomePage.qml
    qml/home/HomeSection.qml
    qml/home/HomeStatusSection.qml
    qml/home/HomeWelcomeCard.qml
    qml/home/QuickTile.qml
    qml/library/ArtistPage.qml
    qml/library/CollectionCard.qml
    qml/library/CollectionCover.qml
    qml/library/CollectionDialogs.qml
    qml/library/CollectionHeader.qml
    qml/library/CollectionPage.qml
    qml/downloads/OfflinePage.qml
    qml/downloads/ConnectionNotice.qml
    qml/downloads/PendingRow.qml
    qml/downloads/PendingStrip.qml
    qml/downloads/ProgressLine.qml
    qml/downloads/StripPill.qml
    qml/downloads/StripRound.qml
    qml/library/AlbumsPage.qml
    qml/library/ArtistAlbumBlock.qml
    qml/library/ArtistRow.qml
    qml/library/ArtistsPage.qml
    qml/library/FindField.qml
    qml/library/FollowPill.qml
    qml/library/LibraryArtistPane.qml
    qml/library/LibraryBar.qml
    qml/library/LibraryCardMenu.qml
    qml/library/LibraryCover.qml
    qml/library/LibraryHeading.qml
    qml/library/LibraryNote.qml
    qml/library/LibraryPart.qml
    qml/library/LibraryScroller.qml
    qml/library/PlaylistsPage.qml
    qml/library/RecentlyAddedPage.qml
    qml/library/SongButton.qml
    qml/library/SongColumns.qml
    qml/library/SongHeart.qml
    qml/library/SongLine.qml
    qml/library/SongMore.qml
    qml/library/LibrarySongTable.qml
    qml/library/LibrarySongRow.qml
    qml/library/SongsPage.qml
    qml/library/LibraryPage.qml
    qml/library/PlayPill.qml
    qml/library/PodcastFollowButton.qml
    qml/library/RoundAction.qml
    qml/library/CatalogArtistHero.qml
    qml/library/FollowButton.qml
    qml/library/ViewSwitch.qml
    qml/player/ConnectPanel.qml
    qml/player/FullscreenBackdrop.qml
    qml/player/FullscreenBody.qml
    qml/player/FullscreenButton.qml
    qml/player/FullscreenHeart.qml
    qml/player/FullscreenPanel.qml
    qml/player/FullscreenPlayButton.qml
    qml/player/FullscreenLyricsLine.qml
    qml/player/FullscreenPlayer.qml
    qml/player/FullscreenSidePanel.qml
    qml/player/FullscreenStations.qml
    qml/player/FullscreenTextButton.qml
    qml/player/LiveLine.qml
    qml/player/LiveRail.qml
    qml/player/PlayerBar.qml
    qml/player/PlayerTrackBlock.qml
    qml/player/QualityBadge.qml
    qml/player/QualityPopover.qml
    qml/player/PlayerTransport.qml
    qml/player/QueueArtGlow.qml
    qml/player/HistoryPanel.qml
    qml/player/HistoryRow.qml
    qml/player/PanelHeading.qml
    qml/player/QueueNowPlaying.qml
    qml/player/SidePanelNote.qml
    qml/player/SpokenLyrics.qml
    qml/player/QueueList.qml
    qml/player/QueueNowPlayingHeader.qml
    qml/player/QueueRail.qml
    qml/player/LyricsNotes.qml
    qml/player/LyricsPanel.qml
    qml/player/LyricsRail.qml
    qml/player/LyricsRailLine.qml
    qml/player/LyricsWaitDots.qml
    qml/player/QueueRow.qml
    qml/player/QueueSectionHeader.qml
    qml/player/RailSectionLabel.qml
    qml/player/SkipSecondsText.qml
    qml/player/SongOnAirButton.qml
    qml/player/SleepTimerButton.qml
    qml/player/SpeedButton.qml
    qml/player/StationList.qml
    qml/player/StationRow.qml
    qml/account/SignInDialog.qml
    qml/search/BrowsePage.qml
    qml/search/CategoryTile.qml
    qml/search/SearchSectionHead.qml
    qml/search/SearchTopCard.qml
    qml/search/UploadsRow.qml
    qml/addons/AddAddonDialog.qml
    qml/addons/AddonButton.qml
    qml/addons/AddonCard.qml
    qml/addons/AddonCardButton.qml
    qml/addons/AddonConnection.qml
    qml/addons/AddonField.qml
    qml/addons/AddonLogo.qml
    qml/addons/AddonShelf.qml
    qml/addons/AddonsPage.qml
    qml/addons/AddonsPausedBanner.qml
    qml/addons/AddonsStyle.qml
    qml/addons/CoverWall.qml
    qml/addons/DashedFrame.qml
    qml/addons/AddonLogoPart.qml
    qml/addons/AddonLogoTile.qml
    qml/addons/MelometaCard.qml
    qml/addons/MelometaLogo.qml
    qml/addons/PlaybackAddonCard.qml
    qml/addons/RadiometaCard.qml
    qml/addons/RadiometaLogo.qml
    qml/settings/SettingsAppLanguageRow.qml
    qml/settings/HistoryImportDialog.qml
    qml/settings/AccountsTopic.qml
    qml/settings/AppearanceTopic.qml
    qml/settings/DataTopic.qml
    qml/settings/LanguageTopic.qml
    qml/settings/LibraryTopic.qml
    qml/settings/PlaybackTopic.qml
    qml/settings/WindowsTopic.qml
    qml/settings/SettingsAbout.qml
    qml/settings/SettingsAccountRow.qml
    qml/settings/SettingsEqualizer.qml
    qml/settings/SettingsFold.qml
    qml/settings/SettingsFoldBody.qml
    qml/settings/SettingsHeader.qml
    qml/settings/SettingsNameRow.qml
    qml/settings/SettingsQualityRow.qml
    qml/settings/SettingsRowFace.qml
    qml/settings/SettingsSearchField.qml
    qml/settings/SettingsTick.qml
    qml/settings/SettingsTopicRow.qml
    qml/settings/SettingsLanguagesSection.qml
    qml/settings/SettingsPage.qml
    qml/settings/SettingsPickerBox.qml
    qml/settings/SettingsRow.qml
    qml/settings/SettingsSection.qml
    qml/settings/SettingsSelectRow.qml
    qml/settings/SettingsButton.qml
    qml/settings/SettingsSpinner.qml
    qml/settings/SettingsConfirmDialog.qml
    qml/settings/SettingsRegionPicker.qml
    qml/settings/SettingsGroup.qml
    qml/settings/SettingsBlock.qml
    qml/settings/SettingsRowText.qml
    qml/settings/SettingsSearchable.qml
    qml/settings/SettingsSelect.qml
    qml/settings/SettingsStyle.qml
    qml/settings/SettingsSwatch.qml
    qml/settings/SettingsSwitch.qml
    qml/settings/SettingsTextField.qml
    qml/settings/SettingsSwitchRow.qml
    qml/settings/ThemeTile.qml
    qml/shell/BrandMark.qml
    qml/shell/ContentPanel.qml
    qml/shell/Direction.qml
    qml/shell/ThisPcOnlyLabel.qml
    qml/shell/GlassSurface.qml
    qml/shell/InViewWatch.qml
    qml/shell/CaptionButton.qml
    qml/shell/CaptionGlyph.qml
    qml/shell/NavItem.qml
    qml/shell/PageBar.qml
    qml/shell/PageHeading.qml
    qml/shell/PageHeadings.qml
    qml/shell/PageHost.qml
    qml/shell/PageSlot.qml
    qml/shell/RetainedPage.qml
    qml/shell/PlaybackSourceDialog.qml
    qml/shell/PlaceholderPage.qml
    qml/shell/ProfileButton.qml
    qml/shell/SidePanel.qml
    qml/shell/ScrollMemory.qml
    qml/shell/Shell.qml
    qml/welcome/WelcomeFlow.qml
    qml/shell/Sidebar.qml
    qml/shell/SidebarFold.qml
    qml/shell/SidebarPlaylistRow.qml
    qml/shell/TitleStrip.qml
    qml/tracks/EqBars.qml
    qml/tracks/TableHeading.qml
    qml/tracks/PlaylistPopup.qml
    qml/tracks/RowSweep.qml
    qml/tracks/TrackMenus.qml
    qml/tracks/TrackNumberCell.qml
    qml/tracks/TrackListView.qml
    qml/tracks/TrackRow.qml
    qml/tracks/TrackTableHead.qml
    qml/tracks/TrackTile.qml)

qt_add_qml_module(lmp_ui
    URI LastMusicPlayer
    VERSION 1.0
    # QML tooling expects the output folder to end with the module path.
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/LastMusicPlayer"
    SOURCES
        app/AppInfo.cpp
        app/AppInfo.h
        dev/GalleryViewModel.cpp
        dev/GalleryViewModel.h
        dev/ThemeTokenListModel.cpp
        dev/ThemeTokenListModel.h
        icons/IconData.h
        icons/IconDataLine.cpp
        icons/IconDataLogos.cpp
        icons/IconDataSolid.cpp
        icons/IconPart.cpp
        icons/IconPart.h
        icons/IconSet.cpp
        icons/IconSet.h
        catalog/ArtistSectionListModel.cpp
        catalog/ArtistSectionListModel.h
        broadcasts/CoverShades.cpp
        broadcasts/CoverShades.h
        broadcasts/EpisodeListModel.cpp
        broadcasts/EpisodeListModel.h
        broadcasts/EpisodeText.cpp
        broadcasts/EpisodeText.h
        broadcasts/LiveRadioViewModel.cpp
        broadcasts/LiveRadioViewModel.h
        broadcasts/PlayedBroadcasts.cpp
        broadcasts/PlayedBroadcasts.h
        broadcasts/PodcastEpisodes.cpp
        broadcasts/PodcastEpisodes.h
        broadcasts/PodcastMenu.cpp
        broadcasts/PodcastMenu.h
        broadcasts/PodcastPlayback.cpp
        broadcasts/PodcastPlayback.h
        broadcasts/PodcastTopicViewModel.cpp
        broadcasts/PodcastTopicViewModel.h
        broadcasts/PodcastViewModel.cpp
        broadcasts/PodcastViewModel.h
        broadcasts/PodcastsViewModel.cpp
        broadcasts/PodcastsViewModel.h
        broadcasts/SavedStationToasts.cpp
        broadcasts/SavedStationToasts.h
        broadcasts/StationStopModel.cpp
        broadcasts/StationStopModel.h
        broadcasts/StationStops.cpp
        broadcasts/StationStops.h
        broadcasts/StationsViewModel.cpp
        broadcasts/StationsViewModel.h
        catalog/AlbumLinkOpener.cpp
        catalog/AlbumLinkOpener.h
        catalog/CatalogArtistViewModel.cpp
        catalog/CatalogArtistViewModel.h
        catalog/SingleSongLookup.cpp
        catalog/SingleSongLookup.h
        catalog/CatalogCardModel.cpp
        catalog/CatalogItemMenu.cpp
        catalog/CatalogItemMenu.h
        catalog/CatalogPageViewModel.cpp
        catalog/CatalogPageViewModel.h
        catalog/CatalogRoutes.cpp
        catalog/CatalogRoutes.h
        catalog/CatalogCardModel.h
        home/AddonHome.cpp
        home/AddonHome.h
        home/CountryCardModel.cpp
        home/CountryCardModel.h
        home/HomeCatalogFeed.cpp
        home/HomeCatalogFeed.h
        home/HomeListModels.cpp
        home/HomeListModels.h
        home/HomeViewModel.cpp
        home/HomeViewModel.h
        home/MixNames.cpp
        home/MixNames.h
        home/SilkLook.cpp
        home/SilkLook.h
        home/WorldCountryPicker.cpp
        home/WorldCountryPicker.h
        home/WorldHome.cpp
        home/WorldHome.h
        home/WorldPagesViewModel.cpp
        home/WorldPagesViewModel.h
        home/WorldSongs.h
        library/AccountArtistsViewModel.cpp
        library/AccountArtistsViewModel.h
        library/ArtistAlbumModel.cpp
        library/ArtistAlbumModel.h
        library/CollectionCardModel.cpp
        library/CollectionCardModel.h
        library/CollectionEditor.cpp
        library/CollectionEditor.h
        library/CollectionViewModel.cpp
        library/CollectionViewModel.h
        library/PlaylistCoverArt.cpp
        library/PlaylistCoverArt.h
        library/LibraryViewModel.cpp
        library/LibraryViewModel.h
        library/LibraryArtistViewModel.cpp
        library/LibraryArtistViewModel.h
        library/LibraryCards.cpp
        library/LibraryCards.h
        library/LocalArtistViewModel.cpp
        library/LocalArtistViewModel.h
        library/SystemPlaylists.cpp
        library/SystemPlaylists.h
        menus/MenuItemListModel.cpp
        motion/AmbientBounce.cpp
        motion/AmbientBounce.h
        motion/AmbientPhase.cpp
        motion/AmbientPhase.h
        motion/CoverFlight.cpp
        motion/CoverFlight.h
        effects/EffectOwnership.cpp
        effects/EffectOwnership.h
        motion/MotionEffects.cpp
        motion/MotionEffects.h
        motion/PageCascade.cpp
        motion/PageCascade.h
        menus/MenuItemListModel.h
        navigation/FocusPlace.cpp
        navigation/FocusPlace.h
        navigation/Navigator.cpp
        navigation/Navigator.h
        navigation/Route.cpp
        navigation/Route.h
        navigation/RouteRules.cpp
        navigation/RouteRules.h
        player/AmbientAccentSampler.cpp
        player/AmbientAccentSampler.h
        player/CoverSource.cpp
        player/CoverSource.h
        player/EmbeddedCoverImageProvider.cpp
        player/EmbeddedCoverImageProvider.h
        player/FullscreenPlayerViewModel.cpp
        player/FullscreenPlayerViewModel.h
        images/ArtworkImageProvider.cpp
        images/ArtworkList.cpp
        images/ArtworkList.h
        images/CountryPictures.cpp
        images/CountryPictures.h
        images/CoverResize.cpp
        images/CoverResize.h
        images/CoverWash.cpp
        images/CoverWash.h
        images/PlaceholderArtImageProvider.cpp
        images/PlaceholderArtImageProvider.h
        images/RadioArt.cpp
        images/RadioArt.h
        images/StationLogo.cpp
        images/StationLogo.h
        images/StationLogoWaits.cpp
        images/StationLogoWaits.h
        images/ArtworkImageProvider.h
        player/PlaybackNoticeToasts.cpp
        player/PlaybackNoticeToasts.h
        player/PlayerBarViewModel.cpp
        player/PlayerBarViewModel.h
        player/PodcastSpeedViewModel.cpp
        player/PodcastSpeedViewModel.h
        player/SleepTimerViewModel.cpp
        player/SleepTimerViewModel.h
        player/QueueListDiff.cpp
        player/QueueListDiff.h
        models/KeyedListModel.h
        player/QueueListModel.cpp
        player/QueueListModel.h
        downloads/OfflineArtistPhotos.cpp
        downloads/OfflineArtistPhotos.h
        downloads/OfflineLibraryRead.cpp
        downloads/OfflineLibraryRead.h
        downloads/OfflineViewModel.cpp
        cast/CastViewModel.cpp
        cast/CastViewModel.h
        addons/AddAddonViewModel.cpp
        addons/AddAddonViewModel.h
        addons/AddonAbilityTexts.cpp
        addons/AddonAbilityTexts.h
        addons/AddonCardColours.cpp
        addons/AddonCardColours.h
        addons/AddonCardPictures.cpp
        addons/AddonCardPictures.h
        addons/AddonsViewModel.cpp
        addons/AddonsViewModel.h
        addons/PlaybackAddonModel.cpp
        addons/PlaybackAddonModel.h
        settings/AppLanguageViewModel.cpp
        settings/AppLanguageViewModel.h
        settings/AudioOutputViewModel.cpp
        settings/EqualizerViewModel.cpp
        settings/EqualizerViewModel.h
        settings/HistoryImportViewModel.cpp
        settings/HistoryImportViewModel.h
        settings/AudioOutputViewModel.h
        downloads/OfflineViewModel.h
        player/LyricsNotesViewModel.cpp
        player/LyricsNotesViewModel.h
        player/LyricsViewModel.cpp
        share/ShareController.cpp
        share/ShareController.h
        player/LyricsViewModel.h
        player/LyricSweep.cpp
        player/LyricSweep.h
        player/SmoothPosition.cpp
        player/SmoothPosition.h
        player/PlayHistoryViewModel.cpp
        player/PlayHistoryViewModel.h
        player/QueueRailViewModel.cpp
        player/QueueRailViewModel.h
        player/QueueRowDrag.cpp
        player/QueueRowDrag.h
        search/SearchSource.cpp
        search/SearchSource.h
        search/SearchViewModel.cpp
        search/SearchViewModel.h
        shell/ConnectivityViewModel.cpp
        shell/ConnectivityViewModel.h
        welcome/WelcomeViewModel.cpp
        welcome/WelcomeViewModel.h
        settings/DataPrivacyViewModel.cpp
    settings/DataPrivacyViewModel.h
    settings/DataSettingsViewModel.cpp
        settings/RegionLanguagesViewModel.cpp
        settings/RegionLanguagesViewModel.h
        settings/DataSettingsViewModel.h
        settings/LibrarySettingsViewModel.cpp
        settings/LibrarySettingsViewModel.h
        settings/SettingsAboutViewModel.cpp
        settings/SettingsAboutViewModel.h
        settings/SettingsViewModel.cpp
        settings/SettingsViewModel.h
        settings/SourceModeViewModel.cpp
        settings/SourceModeViewModel.h
        shell/AppRoot.cpp
        shell/AppRoot.h
        shell/PlaybackKeyGuard.cpp
        shell/PlaybackKeyGuard.h
        shell/ProfileViewModel.cpp
        shell/ProfileViewModel.h
        shell/ShellLayoutViewModel.cpp
        shell/ShellLayoutViewModel.h
        shell/StagedBuild.cpp
        shell/StagedBuild.h
        shell/SidebarListModels.cpp
        shell/SidebarListModels.h
        shell/SidebarPlaylistRead.cpp
        shell/SidebarPlaylistRead.h
        shell/SidebarViewModel.cpp
        shell/SidebarViewModel.h
        shell/WindowChromeViewModel.cpp
        shell/WindowChromeViewModel.h
        theme/ColorMix.cpp
        theme/ColorMix.h
        theme/FontLoader.cpp
        theme/FontLoader.h
        theme/Motion.cpp
        theme/Motion.h
        theme/ShadowLayer.cpp
        theme/ShadowLayer.h
        theme/TextStyles.cpp
        theme/TextStyles.h
        theme/Theme.cpp
        theme/Theme.h
        theme/ThemeColors.cpp
        theme/ThemeColors.h
        theme/ThemeConstants.cpp
        theme/ThemeConstants.h
        theme/ThemeFullscreen.cpp
        theme/ThemeFullscreen.h
        theme/ThemePalette.cpp
        theme/ThemePalette.h
        theme/ThemeSettingsBinding.cpp
        theme/ThemeSettingsBinding.h
        theme/ThemeTypography.cpp
        theme/ThemeTypography.h
        toasts/ToastQueue.cpp
        toasts/ToastQueue.h
        tracks/TrackListModel.cpp
        tracks/TrackListModel.h
        tracks/TrackMenuBuilder.cpp
        tracks/TrackMenuBuilder.h
        tracks/TrackMenuController.cpp
        tracks/TrackMenuController.h
        tracks/QueryTrackSource.cpp
        tracks/QueryTrackSource.h
    QML_FILES ${LMP_UI_QML_FILES}
    RESOURCES
        "${CMAKE_SOURCE_DIR}/assets/fonts/MrDeHaviland-Regular.ttf"
        "${CMAKE_SOURCE_DIR}/assets/fonts/ArchivoExpanded-Black.ttf"
        "${CMAKE_SOURCE_DIR}/assets/fonts/JetBrainsMono-Medium.ttf"
        "${CMAKE_SOURCE_DIR}/assets/logo-256.png"
        "${CMAKE_SOURCE_DIR}/assets/SignInServiceMark.png")

# Every folder that holds a header with a QML-registered type. The generated
# registration code includes those headers by file name only, so each folder
# must be on the include path and header file names must be unique in src/ui.
set(LMP_UI_TYPE_FOLDERS
    app
    broadcasts
    dev
    effects
    home
    icons
    library
    menus
    motion
    search
    navigation
    player
    settings
    shell
    theme
    toasts
    tracks)

target_include_directories(lmp_ui
    PUBLIC "${CMAKE_SOURCE_DIR}/src"
    PRIVATE ${LMP_UI_TYPE_FOLDERS})

target_link_libraries(lmp_ui
    PUBLIC lmp_core Qt6::Concurrent Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Svg)

# Shaders, compiled to .qsb at build time. QML refers to them by their
# resource path, qrc:/qt/qml/LastMusicPlayer/shaders/<name>.qsb.
qt_add_shaders(lmp_ui "lmp_ui_shaders"
    PREFIX "/qt/qml/LastMusicPlayer"
    FILES
        shaders/coverground.frag
        shaders/endfade.frag
        shaders/lyricsweep.frag
        shaders/radioscale.frag
        shaders/radiostage.frag
        shaders/roundedclip.frag
        shaders/roundedcover.frag
        shaders/silk.frag)

# The moods' scenes. Built for Direct3D here: doing it as each first shows would hold up the
# window. They share scene.glsl, which the build does not notice by itself.
set(LMP_MOOD_SCENES
    shaders/moods/any.frag
    shaders/moods/chill.frag
    shaders/moods/commute.frag
    shaders/moods/energize.frag
    shaders/moods/feel-good.frag
    shaders/moods/focus.frag
    shaders/moods/gaming.frag
    shaders/moods/party.frag
    shaders/moods/romance.frag
    shaders/moods/sad.frag
    shaders/moods/sleep.frag
    shaders/moods/workout.frag)
set_property(SOURCE ${LMP_MOOD_SCENES} APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/moods/scene.glsl")
qt_add_shaders(lmp_ui "lmp_ui_mood_scenes"
    PRECOMPILE
    PREFIX "/qt/qml/LastMusicPlayer"
    FILES ${LMP_MOOD_SCENES})

# Pictures for what has none of its own (PlaceholderArtImageProvider): the flat covers.
# artwork.json says which item gets which picture.
qt_add_resources(lmp_ui "placeholderart"
    PREFIX "/placeholderart"
    BASE images/placeholderart
    FILES
        images/placeholderart/artwork.json
        images/placeholderart/covers/avocado.svg
        images/placeholderart/covers/balloon.svg
        images/placeholderart/covers/bicycle.svg
        images/placeholderart/covers/bridge.svg
        images/placeholderart/covers/butterfly.svg
        images/placeholderart/covers/cactus.svg
        images/placeholderart/covers/candle.svg
        images/placeholderart/covers/cat.svg
        images/placeholderart/covers/cherries.svg
        images/placeholderart/covers/city.svg
        images/placeholderart/covers/coffee.svg
        images/placeholderart/covers/confetti.svg
        images/placeholderart/covers/dice.svg
        images/placeholderart/covers/doorway.svg
        images/placeholderart/covers/eclipse.svg
        images/placeholderart/covers/eye.svg
        images/placeholderart/covers/fish.svg
        images/placeholderart/covers/flamingo.svg
        images/placeholderart/covers/forest.svg
        images/placeholderart/covers/fox.svg
        images/placeholderart/covers/gramophone.svg
        images/placeholderart/covers/honeybee.svg
        images/placeholderart/covers/ice-cream.svg
        images/placeholderart/covers/jellyfish.svg
        images/placeholderart/covers/lamp.svg
        images/placeholderart/covers/lighthouse.svg
        images/placeholderart/covers/moon-phases.svg
        images/placeholderart/covers/mosaic.svg
        images/placeholderart/covers/mountain.svg
        images/placeholderart/covers/mushroom.svg
        images/placeholderart/covers/orange.svg
        images/placeholderart/covers/owl.svg
        images/placeholderart/covers/palm.svg
        images/placeholderart/covers/paper-plane.svg
        images/placeholderart/covers/petals.svg
        images/placeholderart/covers/planet.svg
        images/placeholderart/covers/popsicle.svg
        images/placeholderart/covers/pyramids.svg
        images/placeholderart/covers/sailboat.svg
        images/placeholderart/covers/snail.svg
        images/placeholderart/covers/snake.svg
        images/placeholderart/covers/storm.svg
        images/placeholderart/covers/sunflower.svg
        images/placeholderart/covers/swallow.svg
        images/placeholderart/covers/tennis.svg
        images/placeholderart/covers/tent.svg
        images/placeholderart/covers/tulips.svg
        images/placeholderart/covers/turtle.svg
        images/placeholderart/covers/umbrella.svg
        images/placeholderart/covers/vase.svg
        images/placeholderart/covers/volcano.svg
        images/placeholderart/covers/watermelon.svg
        images/placeholderart/covers/wave.svg
        images/placeholderart/covers/whale.svg)

# The finished pictures are not in this repository. Without them, flat covers show instead.
set(LMP_ARTWORK_DIR "${CMAKE_SOURCE_DIR}/private/artwork/pictures" CACHE PATH "Folder with the finished artwork")
file(GLOB_RECURSE lmp_artwork CONFIGURE_DEPENDS "${LMP_ARTWORK_DIR}/*.webp")
# The mixes on Home are painted live instead (shaders/silk.frag).
list(FILTER lmp_artwork EXCLUDE REGEX "/tall-mixes/")
if(lmp_artwork)
    qt_add_resources(lmp_ui "artwork"
        PREFIX "/placeholderart"
        BASE "${LMP_ARTWORK_DIR}"
        FILES ${lmp_artwork})
else()
    message(STATUS "No finished artwork in ${LMP_ARTWORK_DIR}: flat covers are used instead")
endif()

lmp_enable_warnings(lmp_ui)

# The QML compiler turns each QML file into C++ that reads results of C++
# methods through QJSEngine::fromVariant<T>(). For bool, int, double and
# QString that template ends in a branch the compiler can never reach, and
# MSVC reports C4702 inside the Qt header. Silence that one warning in those
# generated files only; hand-written code keeps it.
if(MSVC)
    foreach(qml_file IN LISTS LMP_UI_QML_FILES)
        string(REGEX REPLACE "\\.qml$" "" qml_stem "${qml_file}")
        set_source_files_properties(
            "${CMAKE_CURRENT_BINARY_DIR}/.rcc/qmlcache/lmp_ui_${qml_stem}_qml.cpp"
            TARGET_DIRECTORY lmp_ui
            PROPERTIES COMPILE_OPTIONS /wd4702)
    endforeach()
endif()

lmp_group_sources_by_folder(lmp_ui)
