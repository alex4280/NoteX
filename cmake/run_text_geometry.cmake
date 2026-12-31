# Последовательно запускает проверки геометрии команд, вкладок, редактора, настроек и сообщений.
foreach(required IN ITEMS NOTEX_COMMAND_TEST NOTEX_TAB_TEST NOTEX_EDITOR_TEST
        NOTEX_SETTINGS_TEST NOTEX_MESSAGE_TEST NOTEX_CTEST_COMMAND NOTEX_REPORT_DIR)
    if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
        message(FATAL_ERROR "Missing argument: ${required}")
    endif()
endforeach()

file(MAKE_DIRECTORY "${NOTEX_REPORT_DIR}")
set(test_file "${NOTEX_REPORT_DIR}/CTestTestfile.cmake")
file(WRITE "${test_file}" "# Generated text geometry checks.\n")
foreach(suite IN ITEMS commands tabs editor settings messages)
    if(suite STREQUAL "commands")
        set(executable "${NOTEX_COMMAND_TEST}")
        set(functions commandOverflowAppearanceAndMenuMatchEditor commandOverflowShowsCompleteLabels
            inactiveContextMenuFontRendersForAllMenuRoles hiddenCommandBarCornersFollowTitleBarColor
            zoomMenuScaleGeometry extendedEncodingMenuOpensOnHover statusBarShrinksOnlyPath
            fileChangeIconGeometry printPanelFitsMinimumWindow
            textDirectionMenuAndShortcutsFollowActiveTab documentPanelsFitAllPositions
            commandBarSettingAndTitleMenu editorShadowLeavesActiveTabClear
            editorShadowStaysVisibleDuringTabTransition
            grayTextCoveragePreservesAntialiasing
            textRasterizationSwitchKeepsMetricsAndTransparentMasks
            settingsCategoriesSwitchPagesAndKeepControlsAccessible)
    elseif(suite STREQUAL "tabs")
        set(executable "${NOTEX_TAB_TEST}")
        set(functions tabContextMenuTextMatchesFilePathStyle)
    elseif(suite STREQUAL "settings")
        set(executable "${NOTEX_SETTINGS_TEST}")
        set(functions realWindowGeometryAndScreenshots compactCategoriesAndFormatting
            radioIndicatorUsesSelectedEffectSettings
            categoryHighlightsUseVisibleInsets
            dependencyWarningsFollowSwitches warningIconsCenterOnSwitchRows
            sectionHeadingUsesOpticalCenter
            titleHeaderAndColors settingsAreaBackgroundsAreIndependent
            settingsTitleUsesOpticalCenter settingsCaptionHasSevenPixelGap
            switchesApplyImmediatelyAndRemainAccessible switchLabelsHaveOpticalCenter
            clearButtonAppearanceIsConfigurable
            settingsSearchShadowIsSymmetric
            searchPlaceholderUsesItsOwnFont
            searchResultsShareSurfaceAndWrap searchResultTextUsesVisibleInsets
            searchResultsReserveScrollBarSpace emptySearchResultHasOwnAppearance
            searchResultsScrollReusesPixels searchResultsScrollSettingsApplyImmediately
            wheelOverClosedComboScrollsPage comboPopupMatchesMenus comboPopupEdgesAndScrollBar
            comboPopupTextAndArrowInsets
            comboPopupFullTextAndHighlightGap
            comboPopupFirstOpeningGeometry comboPopupFontNamesStayComplete
            settingValuesIgnoreWheel numberFieldsShareAppearance
            settingsCardsApplyIndependentGaps firstCardHeadingInitialGap
            cardLabelsUseAvailableWidth sectionDescriptionsAndColorSwatches quickColorPickerAndInlineHex
            quickColorSurfacesAndDrag
            colorButtonGapsAreIndependent
            popupHexHasProtectedPrefix
            customizationAppliesToRealWidgets
            customizationControlsAndMenus settingsTypographyAndCenteredSearch
            windowButtonHighlightsKeepOriginalHeight frameAndShadowControlsApply
            sectionHeadersHaveSingleFrame smallerBackArrowKeepsPosition
            fontFamilyTextIsNotClipped fontLabelsHaveNoUnderlines fontPreviewUsesSettingsCard
            nestedSectionsHaveSeparateCards pagesKeepBottomCardSpacing
            appearanceCardsGroupRelatedControls
            textSelectionsAndSearchClearHover sectionCardsHighlightStates categoryNavigationFadesUniformly
            backButtonHighlightHasFivePixelInsets
            scrollBarsHaveRequestedWidthsWithoutMovingContent
            breadcrumbTextHasSixteenPixelInsets cardsOpenPagesAndBreadcrumbsNavigate
            settingsSearchHoverKeepsNormalBorder groupsAndFocusedControlsHaveNoFrames
            breadcrumbStatesAndArrowsAreCentered breadcrumbLabelsHaveEqualInsets breadcrumbRowAndScrollBarEdges roundedFramesHaveUniformThickness)
    elseif(suite STREQUAL "messages")
        set(executable "${NOTEX_MESSAGE_TEST}")
        set(functions cardHasUniformBackground cardUsesRequestedSpacing
            messageLinesHaveEqualVisibleSpacing cardBorderHasUniformThickness
            buttonsHaveRequestedEdgeInsets largeFontsRemainAccessible)
    else()
        set(executable "${NOTEX_EDITOR_TEST}")
        set(functions editorCaretUsesRoundedDesignAndHidesDuringSelection
            editingDoesNotLeaveDotsInViewport rightToLeftCaretIsFullyVisibleAndBlinksAlone
            textDirectionMovesTextBetweenEdges autoScrollMarkerGeometry
            interactiveResizeKeepsEachViewportWidth editorShadowSettingsUpdateVisibleEdge)
    endif()

    set(arguments "${executable}" ${functions} -o -,txt
        -o "${NOTEX_REPORT_DIR}/${suite}.txt,txt"
        -o "${NOTEX_REPORT_DIR}/${suite}.xml,junitxml")
    file(APPEND "${test_file}" "add_test(${suite}")
    foreach(argument IN LISTS arguments)
        file(APPEND "${test_file}" " [==[${argument}]==]")
    endforeach()
    file(APPEND "${test_file}" ")\n")
endforeach()

# CTest сохраняет обычный показ GUI-окон. Прямой execute_process в Windows
# запускает первое окно Qt скрытым через STARTUPINFO и ломает проверку наведения.
# Внешний тест удерживает notex_gui; внутри этой группы прогоны последовательны.
execute_process(COMMAND "${NOTEX_CTEST_COMMAND}"
    --test-dir "${NOTEX_REPORT_DIR}" --output-on-failure --no-tests=error --parallel 1
    RESULT_VARIABLE result
)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Text geometry checks failed (${result}); see ${NOTEX_REPORT_DIR}")
endif()
