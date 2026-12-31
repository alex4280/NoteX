#pragma once

#include <QString>

namespace notex::core {

// Возвращает стабильное представление пути для поиска уже открытого файла.
QString normalizedFileIdentity(const QString& filePath);

} // namespace notex::core
