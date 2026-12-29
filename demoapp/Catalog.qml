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
        }
    ]
}
