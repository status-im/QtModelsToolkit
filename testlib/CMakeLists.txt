find_package(Qt6 REQUIRED COMPONENTS Qml Quick Test)

add_library(${PROJECT_NAME}TestLib
    src/listmodelwrapper.cpp
    src/modelsignalsspy.cpp
    src/modeltestutils.cpp
    src/persistentindexestester.cpp
    src/testmodel.cpp
    src/treemodel.cpp

    include/qtmodelstoolkit/testing/listmodelwrapper.h
    include/qtmodelstoolkit/testing/listmodelwrapper.h
    include/qtmodelstoolkit/testing/modelsignalsspy.h
    include/qtmodelstoolkit/testing/modeltestutils.h
    include/qtmodelstoolkit/testing/persistentindexestester.h
    include/qtmodelstoolkit/testing/testmodel.h
    include/qtmodelstoolkit/testing/treemodel.h
)

target_link_libraries(${PROJECT_NAME}TestLib PUBLIC
    Qt6::Core
    Qt6::Qml
    Qt6::Quick
    Qt6::Test
)

target_include_directories(${PROJECT_NAME}TestLib PUBLIC include)
