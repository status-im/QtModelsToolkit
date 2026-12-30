import QtQml

// Structure of the app: entries presented in the navigation menu along with
// their examples, located in the "examples" directory.
QtObject {
    readonly property var entries: [
        {
            group: "Proxy models",
            name: "ConcatModel",
            examples: [
                { title: "Different sources", file: "ConcatModelBasics" },
                { title: "Expected roles", file: "ConcatModelExpectedRoles" },
                { title: "One source many times", file: "ConcatModelSharedSource" }
            ]
        },
        {
            group: "Proxy models",
            name: "GroupingModel",
            examples: [
                { title: "Grouping by a role", file: "GroupingModelBasics" },
                { title: "Filtered source", file: "GroupingModelFiltering" }
            ]
        },
        {
            group: "Proxy models",
            name: "KeySetFilterModel",
            examples: [
                { title: "Selecting keys", file: "KeySetFilterModelBasics" },
                { title: "Swapping sets of keys", file: "KeySetFilterModelSwapping" }
            ]
        },
        {
            group: "Proxy models",
            name: "LeftJoinModel",
            examples: [
                { title: "Joining two models", file: "LeftJoinModelBasics" },
                { title: "Choosing joined roles", file: "LeftJoinModelRolesToJoin" }
            ]
        },
        {
            group: "Proxy models",
            name: "MovableModel",
            examples: [
                { title: "Custom order", file: "MovableModelBasics" },
                { title: "Saving the order", file: "MovableModelSavingOrder" }
            ]
        },
        {
            group: "Proxy models",
            name: "ObjectProxyModel",
            examples: [
                { title: "Computed roles", file: "ObjectProxyModelBasics" },
                { title: "Transforming submodels", file: "ObjectProxyModelSubmodels" }
            ]
        },
        {
            group: "Proxy models",
            name: "ReverseProxyModel",
            examples: [
                { title: "Reversed order", file: "ReverseProxyModelBasics" }
            ]
        },
        {
            group: "Proxy models",
            name: "RolesOverlayModel",
            examples: [
                { title: "Values bound to keys", file: "RolesOverlayModelBasics" },
                { title: "Sorting and restoring", file: "RolesOverlayModelSorting" }
            ]
        },
        {
            group: "Proxy models",
            name: "RolesRenamingModel",
            examples: [
                { title: "Renaming roles", file: "RolesRenamingModelBasics" }
            ]
        },
        {
            group: "Proxy models",
            name: "WritableProxyModel",
            examples: [
                { title: "Editing and saving", file: "WritableProxyModelEditing" },
                { title: "Removals in the source", file: "WritableProxyModelRemovals" },
                { title: "Replacing the source", file: "WritableProxyModelReplacing" }
            ]
        },
        {
            group: "Utilities",
            name: "FunctionAggregator",
            examples: [
                { title: "Custom aggregations", file: "FunctionAggregatorBasics" }
            ]
        },
        {
            group: "Utilities",
            name: "ModelChangeTracker",
            examples: [
                { title: "Bindings reading rows", file: "ModelChangeTrackerBasics" }
            ]
        },
        {
            group: "Utilities",
            name: "ModelCount",
            examples: [
                { title: "Row count in bindings", file: "ModelCountBasics" }
            ]
        },
        {
            group: "Utilities",
            name: "ModelEntry",
            examples: [
                { title: "Binding to a row", file: "ModelEntryBasics" },
                { title: "Caching a removed row", file: "ModelEntryCaching" }
            ]
        },
        {
            group: "Utilities",
            name: "ModelQuery",
            examples: [
                { title: "Reading and searching", file: "ModelQueryBasics" },
                { title: "Persistent index", file: "ModelQueryPersistentIndex" }
            ]
        },
        {
            group: "Utilities",
            name: "SnapshotModel",
            examples: [
                { title: "Copy of a model", file: "SnapshotModelBasics" }
            ]
        },
        {
            group: "Utilities",
            name: "SnapshotObject",
            examples: [
                { title: "Copy of an object", file: "SnapshotObjectBasics" }
            ]
        },
        {
            group: "Utilities",
            name: "SumAggregator",
            examples: [
                { title: "Sum of a role", file: "SumAggregatorBasics" }
            ]
        }
    ]
}
