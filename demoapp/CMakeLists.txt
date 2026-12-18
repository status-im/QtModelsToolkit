set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick)

add_executable(demo-app main.cpp qml.qrc)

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
