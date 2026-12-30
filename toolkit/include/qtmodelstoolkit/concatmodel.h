#pragma once

#include <QAbstractListModel>
#include <QQmlListProperty>
#include <QQmlParserStatus>
#include <QPersistentModelIndex>
#include <QPointer>

#include <memory>
#include <unordered_map>
#include <vector>

namespace qtmt {

class SourceModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QAbstractItemModel* model READ model
                   WRITE setModel NOTIFY modelChanged)

    Q_PROPERTY(QVariant markerRoleValue READ markerRoleValue
                   WRITE setMarkerRoleValue NOTIFY markerRoleValueChanged)

public:
    explicit SourceModel(QObject* parent = nullptr);

    void setModel(QAbstractItemModel* model);
    QAbstractItemModel* model() const;

    void setMarkerRoleValue(const QVariant& markerRoleValue);
    const QVariant& markerRoleValue() const;

signals:
    void modelAboutToBeChanged();
    void modelChanged();
    void markerRoleValueChanged();

private:
    QPointer<QAbstractItemModel> m_model;
    QVariant m_markerRoleValue;
};

class ConcatModel : public QAbstractListModel, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(QQmlListProperty<qtmt::SourceModel> sources READ sources CONSTANT)

    Q_PROPERTY(QString markerRoleName READ markerRoleName
                   WRITE setMarkerRoleName NOTIFY markerRoleNameChanged)

    Q_PROPERTY(QStringList expectedRoles READ expectedRoles
                   WRITE setExpectedRoles NOTIFY expectedRolesChanged)

    Q_PROPERTY(bool propagateResets READ propagateResets
                   WRITE setPropagateResets NOTIFY propagateResetsChanged)
public:
    explicit ConcatModel(QObject *parent = nullptr);

    QQmlListProperty<SourceModel> sources();

    void setMarkerRoleName(const QString& markerRoleName);
    const QString& markerRoleName() const;

    void setExpectedRoles(const QStringList& expectedRoles);
    const QStringList& expectedRoles() const;

    void setPropagateResets(bool propagateResets);
    bool propagateResets() const;

    Q_INVOKABLE int sourceModelRow(int row) const;
    Q_INVOKABLE QAbstractItemModel* sourceModel(int row) const;
    Q_INVOKABLE int fromSourceRow(const QAbstractItemModel* model, int row) const;

    // QAbstractItemModel interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    QHash<int, QByteArray> roleNames() const override;

    // QQmlParserStatus interface
    void classBegin() override;
    void componentComplete() override;

signals:
    void markerRoleNameChanged();
    void expectedRolesChanged();
    void propagateResetsChanged();

private:
    static constexpr auto s_defaultMarkerRoleName = "whichModel";

    std::pair<SourceModel*, int> sourceForIndex(int index) const;

    void initRoles();

    void initRolesMapping(int index, QAbstractItemModel* model);
    void initRolesMapping();

    void initAllModelsSlots();
    void connectModelSlots(int index, QAbstractItemModel* model);
    void disconnectModelSlots(int index);

    bool isLayoutChangeInProgress() const;
    void beginSourceLayoutChange(int sourceIndex, LayoutChangeHint hint);
    void endSourceLayoutChange(int sourceIndex, LayoutChangeHint hint);

    void replaceSourceRows(int sourceIndex);

    void beginSourceReset(int sourceIndex);
    void endSourceReset(int sourceIndex);

    int rowCountInternal() const;
    int toSourceRow(int sourceIndex, int row) const;
    int fromSourceRow(int sourceIndex, int row) const;
    std::pair<int, int> fromSourceRows(int sourceIndex, int first,
                                       int last) const;
    int countPrefix(int sourceIndex) const;
    void fetchRowCounts();
    void initializeIfNotEmpty(bool asReset = false);

    QVector<int> mapFromSourceRoles(int sourceIndex,
                                    const QVector<int>& sourceRoles) const;

    QList<SourceModel*> m_sources;
    QStringList m_expectedRoles;
    bool m_propagateResets = false;

    QString m_markerRoleName = s_defaultMarkerRoleName;
    int m_markerRole = 0;

    bool m_initialized = false;

    // Contexts of connections to source models, one per source
    std::vector<std::unique_ptr<QObject>> m_slotsContexts;

    QHash<int, QByteArray> m_roleNames;
    std::unordered_map<QByteArray, int> m_nameRoles;

    std::vector<std::unordered_map<int, int>> m_rolesMappingFromSource;
    std::vector<std::unordered_map<int, int>> m_rolesMappingToSource;
    std::vector<bool> m_rolesMappingInitializationFlags;
    std::vector<int> m_rowCounts;

    // Range of rows present in the source model but not exposed, see
    // toSourceRow().
    struct HiddenRows {
        int first = 0;
        int count = 0;
    };

    std::vector<HiddenRows> m_hiddenRows;

    // Move started in the source model but not exposed yet
    struct Move {
        int first = 0;
        int last = -1;
        int destination = 0;

        // index of the first moved row, updated by the source model just before
        // notifying the end of the move
        QPersistentModelIndex firstIndex {};

        // set when another source sharing the same underlying model is already
        // moved
        bool sharedModelMoved = false;

        bool isPending() const { return first <= last; }

        // rows are already moved in the source model
        bool isDone() const {
            return isPending()
                    && (sharedModelMoved || firstIndex.row() != first);
        }
        int map(int row) const;
        Move inverted() const;
    };

    std::vector<Move> m_moves;

    // State of layout change per source. Layout changes of multiple sources may
    // overlap, they are exposed as a single one.
    struct LayoutChange {
        bool inProgress = false;

        // finished or in progress, not applied to ConcatModel yet
        bool pending = false;

        // persistent indexes of ConcatModel and corresponding indexes of the
        // source
        QModelIndexList proxyIndexes;
        QList<QPersistentModelIndex> sourceIndexes;
    };

    std::vector<LayoutChange> m_layoutChanges;

    // Used when resets are propagated. Resets of multiple sources may overlap,
    // they are exposed as a single one.
    std::vector<bool> m_resetsInProgress;
};

} // namespace qtmt

