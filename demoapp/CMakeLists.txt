find_package(Qt6 REQUIRED COMPONENTS Quick)

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

qt_add_executable(demo-app
  main.cpp
  demosnapshots.cpp demosnapshots.h
)

set_source_files_properties(components/Theme.qml
  PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(demo-app
  URI QtModelsToolkitDemo
  VERSION 1.0
  SOURCES
    demosourcemodel.cpp demosourcemodel.h
    snippetreader.cpp snippetreader.h
  QML_FILES
    Catalog.qml
    Main.qml
    components/CodeView.qml
    components/DemoListModel.qml
    components/ExamplePage.qml
    components/FlowArrow.qml
    components/Icon.qml
    components/InfoBox.qml
    components/InfoPanel.qml
    components/ItemCard.qml
    components/ModelPanel.qml
    components/ModelRow.qml
    components/NavigationMenu.qml
    components/Panel.qml
    components/PanelHeader.qml
    components/RoleTag.qml
    components/SignalLog.qml
    components/SignalLogView.qml
    components/SourcePanel.qml
    components/SubmodelTags.qml
    components/Theme.qml
    controls/DemoButton.qml
    controls/DemoCheckBox.qml
    controls/DemoComboBox.qml
    controls/DemoSlider.qml
    controls/DemoTextField.qml
    controls/FocusRing.qml
    controls/IconButton.qml
    examples/ConcatModelBasics.qml
    examples/ConcatModelExpectedRoles.qml
    examples/ConcatModelSharedSource.qml
    examples/FunctionAggregatorBasics.qml
    examples/GroupingModelBasics.qml
    examples/GroupingModelFiltering.qml
    examples/KeySetFilterModelBasics.qml
    examples/KeySetFilterModelSwapping.qml
    examples/LeftJoinModelBasics.qml
    examples/LeftJoinModelRolesToJoin.qml
    examples/ModelChangeTrackerBasics.qml
    examples/ModelCountBasics.qml
    examples/ModelEntryBasics.qml
    examples/ModelEntryCaching.qml
    examples/ModelQueryBasics.qml
    examples/ModelQueryPersistentIndex.qml
    examples/MovableModelBasics.qml
    examples/MovableModelSavingOrder.qml
    examples/ObjectProxyModelBasics.qml
    examples/ObjectProxyModelSubmodels.qml
    examples/ReverseProxyModelBasics.qml
    examples/RolesOverlayModelBasics.qml
    examples/RolesOverlayModelSorting.qml
    examples/RolesRenamingModelBasics.qml
    examples/SnapshotModelBasics.qml
    examples/SnapshotObjectBasics.qml
    examples/SumAggregatorBasics.qml
    examples/WritableProxyModelEditing.qml
    examples/WritableProxyModelRemovals.qml
    examples/WritableProxyModelReplacing.qml
)

# headers of the registered types are included by the generated code
target_include_directories(demo-app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

include(FetchContent)

# the pinned SortFilterProxyModel looks for Qt 5 unless told otherwise
set(QT_VERSION_MAJOR 6)

FetchContent_Declare(
  SortFilterProxyModel
  GIT_REPOSITORY https://github.com/status-im/SortFilterProxyModel.git
  GIT_TAG 6477b1e465b02f18007900125864cdfa812ba8ad
)

FetchContent_MakeAvailable(SortFilterProxyModel)
target_compile_options(SortFilterProxyModel PRIVATE -w)

target_link_libraries(demo-app
  PRIVATE ${PROJECT_NAME} Qt6::Quick SortFilterProxyModel)
