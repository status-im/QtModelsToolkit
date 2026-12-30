# QtModelsToolkit

**QtModelsToolkit** is a set of proxy models and utilities for working with Qt's
`QAbstractItemModel` and its derivatives, designed to make model manipulation
and integration easier, especially in QML applications.

It allows to manipulate data in a simple, declarative way without the need to
create custom models in C++.

The library was originally created as part of the
[Status Desktop](https://github.com/status-im/status-desktop) project, then
split off into a separate repository. The earlier git history of the toolkit
can be found in Status Desktop repository at that [point](https://github.com/status-im/status-desktop/tree/06ec58e2e47b88bf213f2fc6f6950b9ecfb216c9).

Online documentation can be found here: https://status-im.github.io/QtModelsToolkit/

> [!IMPORTANT]  
> This library works great with the [SFPM](https://github.com/oKcerG/SortFilterProxyModel)
> library, but it's best to use a [patched version](https://github.com/status-im/SortFilterProxyModel)
> that includes many fixes that ensure both libraries work together seamlessly.

## Features

### Proxy models

- **ConcatModel**
  A proxy model that allows concatenating multiple source models by rows.
  The model performs all the necessary roles mapping internally.

- **LeftJoinModel**
  Supports joining two models, combining their data based on value of the role
  specified as a joining role. Works like a dynamic LEFT JOIN from SQL.
    
- **KeySetFilterModel**
  A filter proxy accepting rows whose key role value is in a set of keys.
  Costs one hash lookup per row; the whole set is swapped and re-filtered
  at once.

- **MovableModel**
  A proxy model that allows rows to be reordered without modifying the source
  model.
  
- **GroupingModel**
  A proxy model that groups items from a source model based on value of role
  specified as the grouping role.
  
- **ObjectProxyModel**
  Swiss Army knife of proxy models. It allows to create new roles and modify
  existing ones using a delegate defined in QML.

- **WritableProxyModel**
  A proxy model that allows editing and tracking of changes independently from
  the source model in a very efficient way. Also allows to delete rows.
  
- **RolesOverlayModel**
  A proxy model adding writable roles with default values, stored per value of
  a key role (not per row), so sorting/filtering on them stays cheap.

- **RolesRenamingModel**
  A proxy model that allows easily rename model roles.


### Utilities

- **ModelEntry**
  A component representing a single model's entry in a fully dynamic way.
  Additionally it can be configured to cache the entry when removed from the
  source model.
  
- **ModelChangeTracker**
  Counts changes of a model, which allows to re-evaluate bindings reading its
  content.

- **ModelQuery**
  Utility functions to inspect and query models, e.g. retrieving row data or
  role names.

- **SnapshotModel**
  A model that takes a snapshot of another model's state for later inspection
  or display.
  
- **Aggregators**
  A set of components that allows to calculate the value from the entire model
  in a dynamic way, reacting to changes in the model.
  

## Assumptions

- **Roles of a source model are either not available at all or complete.**
  A model may have no roles at the beginning and get all of them later, e.g.
  a `ListModel` on the first insertion. Adding roles to the already existing
  ones, without resetting the model, is not supported. Note that `ListModel`
  allows that, so all its elements should have the same set of roles.
- **Rows are not moved between the top level and nested levels of a source
  model.** Models exposing a flat list, e.g. `MovableModel` or `ModelEntry`, use
  only the top-level rows of a tree model. Changes of nested rows are ignored,
  but after moving rows between these levels the content may be outdated until
  the source model is reset.

## Getting Started

### Requirements

- Qt 6 (Core and QML modules), tested with Qt 6.8 and 6.12. The last version
  supporting Qt 5.15 is tagged `qt5-last`.
- C++17 or newer
- CMake 3.24+

### Building

To build stand-alone (to run the demo app or for development), clone the
repository and use CMake to build:

```bash
git clone https://github.com/status-im/QtModelsToolkit.git
cd QtModelsToolkit
mkdir build && cd build
cmake .. -DQTMODELSTOOLKIT_BUILD_DEMO_APP=ON -DQTMODELSTOOLKIT_BUILD_TESTS=ON
cmake --build . -j
```

Build flags:
- `QTMODELSTOOLKIT_BUILD_TOOLKIT`: Build the toolkit (default ON)
- `QTMODELSTOOLKIT_BUILD_DEMO_APP`: Build demo application (default OFF)
- `QTMODELSTOOLKIT_BUILD_TESTLIB`: Build testing utilities library (default OFF)
- `QTMODELSTOOLKIT_BUILD_TESTS`: Build tests (default OFF)

#### Running demo app
```bash
./demoapp/demo-app
```

The demo app presents every model and utility with interactive examples. They
also show the most important part of the code and the emitted signals. The
examples are located in `demoapp/examples`.

#### Running tests
```bash
ctest --output-on-failure --test-dir tests
```

#### Generating docs
```bash
mkdir build && cd build
cmake ..
cmake --build . --target qdoc
```


### Integration

The simplest integration method is to use `FetchContent`:

```cmake
include(FetchContent)
FetchContent_Declare(
  QtModelsToolkit
  GIT_REPOSITORY https://github.com/status-im/QtModelsToolkit.git
  GIT_TAG master
)

FetchContent_MakeAvailable(QtModelsToolkit)

target_link_libraries(<YourTarget> QtModelsToolkit)
```

Alternatively the library can be integrated using git submodules:
```cmake
# QtModelsToolkit fetched as a submodule to vendor directory
add_subdirectory(vendor/QtModelsToolkit)
target_link_libraries(<YourTarget> QtModelsToolkit)
```

A sample project is available here: https://github.com/status-im/QtModelsToolkit-Example.
Also [Status Desktop](https://github.com/status-im/status-desktop) is a great
source of examples, where the toolkit is used in a real app.

## License

Mozilla Public License Version 2.0. See [LICENSE](LICENSE) for details.
