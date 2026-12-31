#include "ui/platform/file_dialog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QWidget>

#include <qt_windows.h>
#include <shobjidl.h>

#include <memory>

namespace notex::ui {
namespace {

struct Release final {
    void operator()(IUnknown* value) const noexcept {
        if (value)
            value->Release();
    }
};
struct FreeTaskMemory final {
    void operator()(wchar_t* value) const noexcept { CoTaskMemFree(value); }
};

FileDialogResult failure(const HRESULT result) {
    return {{},
            QCoreApplication::translate(
                "FileDialog",
                "Не удалось открыть системный диалог выбора файла (код %1). Повторите попытку.")
                .arg(QString::number(static_cast<quint32>(result), 16))};
}

struct ComSession final {
    HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComSession() {
        if (SUCCEEDED(result))
            CoUninitialize();
    }
};

} // namespace

FileDialogResult chooseDocumentFile(QWidget* parent, const QString& suggestedPath,
                                    const bool save) {
    const ComSession com;
    if (FAILED(com.result))
        return failure(com.result);
    IFileDialog* rawDialog = nullptr;
    HRESULT result = CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr,
                                      CLSCTX_INPROC_SERVER, IID_IFileDialog,
                                      reinterpret_cast<void**>(&rawDialog));
    if (FAILED(result))
        return failure(result);
    const std::unique_ptr<IFileDialog, Release> dialog(rawDialog);
    FILEOPENDIALOGOPTIONS options = {};
    result = dialog->GetOptions(&options);
    if (FAILED(result))
        return failure(result);
    options |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR;
    options |= save ? FOS_OVERWRITEPROMPT | FOS_NOREADONLYRETURN : FOS_FILEMUSTEXIST;
    result = dialog->SetOptions(options);
    if (FAILED(result))
        return failure(result);
    const QString title =
        QCoreApplication::translate("MainWindow", save ? "Сохранить как" : "Открыть");
    const QString textFilter = QCoreApplication::translate("MainWindow", "Текстовые файлы");
    const QString allFilter = QCoreApplication::translate("MainWindow", "Все файлы");
    const COMDLG_FILTERSPEC filters[] = {
        {reinterpret_cast<const wchar_t*>(textFilter.utf16()), L"*.txt"},
        {reinterpret_cast<const wchar_t*>(allFilter.utf16()), L"*"}};
    result = dialog->SetTitle(reinterpret_cast<const wchar_t*>(title.utf16()));
    if (FAILED(result))
        return failure(result);
    result = dialog->SetFileTypes(2, filters);
    if (FAILED(result))
        return failure(result);
    if (!save) {
        result = dialog->SetFileTypeIndex(2); // «Все файлы», включая имена без расширения.
        if (FAILED(result))
            return failure(result);
    }
    if (!suggestedPath.isEmpty()) {
        const QFileInfo suggested(suggestedPath);
        const QString name = suggested.fileName();
        result = dialog->SetFileName(reinterpret_cast<const wchar_t*>(name.utf16()));
        if (FAILED(result))
            return failure(result);
        if (suggested.isAbsolute()) {
            IShellItem* rawFolder = nullptr;
            const QString folderPath = QDir::toNativeSeparators(suggested.absolutePath());
            result = SHCreateItemFromParsingName(
                reinterpret_cast<const wchar_t*>(folderPath.utf16()), nullptr, IID_IShellItem,
                reinterpret_cast<void**>(&rawFolder));
            const std::unique_ptr<IShellItem, Release> folder(rawFolder);
            if (SUCCEEDED(result))
                dialog->SetFolder(folder.get());
        }
    }
    result = dialog->Show(parent ? reinterpret_cast<HWND>(parent->winId()) : nullptr);
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return {};
    if (FAILED(result))
        return failure(result);
    IShellItem* rawItem = nullptr;
    result = dialog->GetResult(&rawItem);
    if (FAILED(result))
        return failure(result);
    const std::unique_ptr<IShellItem, Release> item(rawItem);
    wchar_t* rawPath = nullptr;
    result = item->GetDisplayName(SIGDN_FILESYSPATH, &rawPath);
    const std::unique_ptr<wchar_t, FreeTaskMemory> path(rawPath);
    if (FAILED(result))
        return failure(result);
    return {QDir::fromNativeSeparators(QString::fromWCharArray(path.get())), {}};
}

} // namespace notex::ui
