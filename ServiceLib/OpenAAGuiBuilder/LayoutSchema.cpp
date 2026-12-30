#include "LayoutSchema.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>

namespace {

QString normalizedOptionalString(const QJsonValue &val)
{
    if (val.isNull() || val.isUndefined()) {
        return QString();
    }
    const QString text = val.toString().trimmed();
    const QString lower = text.toLower();
    if (text.isEmpty() || lower == QStringLiteral("null") || lower == QStringLiteral("none") || text == QStringLiteral("-")) {
        return QString();
    }
    return text;
}

QStringList parseStringArray(const QJsonValue &val)
{
    QStringList out;
    if (!val.isArray()) {
        return out;
    }
    const QJsonArray arr = val.toArray();
    out.reserve(arr.size());
    for (const QJsonValue &elem : arr) {
        const QString s = elem.toString().trimmed();
        if (!s.isEmpty()) {
            out.append(s);
        }
    }
    return out;
}

bool topologicalOrder(
    const QList<ComponentSpec> &input,
    QList<ComponentSpec> &orderedOut,
    QStringList &warnings)
{
    QHash<QString, int> indexByName;
    indexByName.reserve(input.size());
    for (int i = 0; i < input.size(); ++i) {
        indexByName.insert(input.at(i).instanceName, i);
    }

    // State: 0 = unvisited, 1 = visiting (on stack), 2 = visited
    QList<int> state(input.size(), 0);
    orderedOut.clear();
    orderedOut.reserve(input.size());

    QList<ComponentSpec> mutableCopy = input;

    for (int startIdx = 0; startIdx < mutableCopy.size(); ++startIdx) {
        if (state.at(startIdx) == 2) {
            continue;
        }

        // Iterative DFS to guarantee parent-before-child order without deep recursion.
        QList<int> stack;
        stack.append(startIdx);

        while (!stack.isEmpty()) {
            const int current = stack.last();
            if (state.at(current) == 2) {
                stack.removeLast();
                continue;
            }

            if (state.at(current) == 0) {
                state[current] = 1;
                const QString parentName = mutableCopy.at(current).parentInstance;
                if (!parentName.isEmpty()) {
                    const int parentIdx = indexByName.value(parentName, -1);
                    if (parentIdx == -1 || parentIdx == current) {
                        warnings.append(
                            QStringLiteral("Component '%1' references missing or self parent '%2'; promoted to top-level.")
                                .arg(mutableCopy.at(current).instanceName, parentName));
                        mutableCopy[current].parentInstance.clear();
                        mutableCopy[current].tabName.clear();
                    } else if (state.at(parentIdx) == 1) {
                        warnings.append(
                            QStringLiteral("Cycle detected involving '%1' and '%2'; detaching parent link.")
                                .arg(mutableCopy.at(current).instanceName, parentName));
                        mutableCopy[current].parentInstance.clear();
                        mutableCopy[current].tabName.clear();
                    } else if (state.at(parentIdx) == 0) {
                        stack.append(parentIdx);
                        continue;
                    }
                }
            }

            state[current] = 2;
            orderedOut.append(mutableCopy.at(current));
            stack.removeLast();
        }
    }

    return true;
}

} // namespace

LayoutParseResult LayoutSchema::loadFromFile(const QString &jsonFilePath)
{
    LayoutParseResult result;

    QFile file(jsonFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        result.errorMessage = QStringLiteral("Failed to open input JSON file: %1 (%2)")
                                  .arg(jsonFilePath, file.errorString());
        return result;
    }

    const QByteArray rawBytes = file.readAll();
    file.close();
    return parseJsonBytes(rawBytes);
}

LayoutParseResult LayoutSchema::parseJsonBytes(const QByteArray &jsonBytes)
{
    LayoutParseResult result;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        result.errorMessage = QStringLiteral("Invalid JSON at byte offset %1: %2")
                                  .arg(parseError.offset)
                                  .arg(parseError.errorString());
        return result;
    }

    const QJsonObject rootObj = doc.object();
    LayoutDocument layout;
    layout.screenWidth = qMax(320, rootObj.value(QStringLiteral("screen_width")).toInt(1920));
    layout.screenHeight = qMax(240, rootObj.value(QStringLiteral("screen_height")).toInt(1080));
    layout.resolution = rootObj.value(QStringLiteral("resolution")).toString(
        QStringLiteral("%1x%2").arg(layout.screenWidth).arg(layout.screenHeight));
    layout.mode = rootObj.value(QStringLiteral("mode")).toString();
    layout.detectedDefect = rootObj.value(QStringLiteral("detected_defect")).toString();
    layout.recommendedAlgorithm = rootObj.value(QStringLiteral("recommended_algorithm")).toString();
    layout.analysisSummary = rootObj.value(QStringLiteral("analysis_summary")).toString();

    const QJsonValue compsVal = rootObj.value(QStringLiteral("components"));
    if (!compsVal.isArray()) {
        result.errorMessage = QStringLiteral("JSON root object is missing a 'components' array.");
        return result;
    }

    const QJsonArray compsArr = compsVal.toArray();
    if (compsArr.isEmpty()) {
        result.errorMessage = QStringLiteral("The 'components' array is empty.");
        return result;
    }

    QList<ComponentSpec> parsed;
    parsed.reserve(compsArr.size());
    QSet<QString> usedInstances;

    for (int i = 0; i < compsArr.size(); ++i) {
        if (!compsArr.at(i).isObject()) {
            result.warnings.append(QStringLiteral("Skipped non-object entry at components[%1].").arg(i));
            continue;
        }
        const QJsonObject obj = compsArr.at(i).toObject();

        ComponentSpec spec;
        spec.dllRoot = obj.value(QStringLiteral("dll_root")).toString().trimmed();
        spec.dllName = obj.value(QStringLiteral("dll_name")).toString().trimmed();
        if (spec.dllRoot.isEmpty() || spec.dllName.isEmpty()) {
            result.warnings.append(
                QStringLiteral("Skipped components[%1] because dll_root or dll_name is empty.").arg(i));
            continue;
        }

        QString inst = obj.value(QStringLiteral("instance_name")).toString().trimmed();
        if (inst.isEmpty()) {
            inst = spec.dllName;
        }
        QString uniqueInst = inst;
        int suffix = 2;
        while (usedInstances.contains(uniqueInst)) {
            uniqueInst = QStringLiteral("%1_%2").arg(inst).arg(suffix);
            ++suffix;
        }
        usedInstances.insert(uniqueInst);
        spec.instanceName = uniqueInst;

        spec.parentInstance = normalizedOptionalString(obj.value(QStringLiteral("parent_instance")));
        spec.tabName = normalizedOptionalString(obj.value(QStringLiteral("tab_name")));
        spec.zone = obj.value(QStringLiteral("zone")).toString(QStringLiteral("RIGHT_MIDDLE")).trimmed();
        spec.containerType = obj.value(QStringLiteral("container_type")).toString(QStringLiteral("none")).trimmed().toLower();
        spec.childDirection = obj.value(QStringLiteral("child_direction")).toString(QStringLiteral("vertical")).trimmed().toLower();
        spec.labelText = obj.value(QStringLiteral("label_text")).toString().trimmed();
        spec.roleJa = obj.value(QStringLiteral("role_ja")).toString().trimmed();
        spec.alignment = obj.value(QStringLiteral("alignment")).toString(QStringLiteral("None")).trimmed();
        if (spec.alignment.isEmpty()) {
            spec.alignment = QStringLiteral("None");
        }
        spec.tabs = parseStringArray(obj.value(QStringLiteral("tabs")));
        spec.properties = obj.value(QStringLiteral("properties")).toObject();

        spec.x = obj.value(QStringLiteral("x")).toInt(0);
        spec.y = obj.value(QStringLiteral("y")).toInt(0);
        spec.width = qMax(16, obj.value(QStringLiteral("width")).toInt(100));
        spec.height = qMax(16, obj.value(QStringLiteral("height")).toInt(40));
        spec.absX = obj.value(QStringLiteral("abs_x")).toInt(spec.x);
        spec.absY = obj.value(QStringLiteral("abs_y")).toInt(spec.y);

        parsed.append(spec);
    }

    if (parsed.isEmpty()) {
        result.errorMessage = QStringLiteral("No valid component entries found in JSON.");
        return result;
    }

    topologicalOrder(parsed, layout.components, result.warnings);

    result.document = layout;
    result.success = true;
    return result;
}
