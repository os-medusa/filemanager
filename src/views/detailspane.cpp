// SPDX-License-Identifier: BSD-3-Clause

#include "views/detailspane.h"
#include "core/dates.h"
#include "core/standardfolders.h"
#include "core/thumbnails.h"
#include "model/foldermodel.h"
#include "preview/previewcontroller.h"

#include "base/i18n.h"
#include "base/mime_database.h"
#include "ui/color_provider.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace fm {

using cutefish::i18n::tr;
using cutefish::i18n::trn;

namespace {
constexpr double kMargin = 14;
constexpr double kPreviewHeight = 140;
}

class DetailsPane::Column : public ui::View
{
public:
    Column()
    {
        title = addChild<ui::Label>();
        title->setWeight(600);
        prompt = addChild<ui::Label>();
        prompt->setWrap(true);
        prompt->setTextAlignment(ui::Label::TextAlignment::Center);
        icon = addChild<ui::ThemeIcon>(std::string(), 96);
        icon->setImageProviderLookup(true);
        image = addChild<ui::ImageView>();
        image->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
        image->setCornerRadius(6);
        excerpt = addChild<ui::Label>();
        excerpt->setName("detailsExcerpt");
        excerpt->setWrap(true);
        excerpt->setWrapAnywhere(true);
        excerpt->setMaximumLineCount(8);
        name = addChild<ui::Label>();
        name->setName("detailsFileName");
        name->setWeight(700);
        name->setWrap(true);
        name->setWrapAnywhere(true);
        for (auto& field : fields) {
            field.caption = addChild<ui::Label>();
            field.caption->setWeight(600);
            field.value = addChild<ui::Label>();
            field.value->setWrap(true);
            field.value->setWrapAnywhere(true);
        }
        fields[0].value->setName("detailsFileType");
        fields[1].value->setName("detailsFileSize");
    }

    void setField(size_t i, const std::string& caption, const std::string& value)
    {
        fields[i].caption->setText(caption);
        fields[i].value->setText(value);
        fields[i].caption->setVisible(!value.empty());
        fields[i].value->setVisible(!value.empty());
    }

    double heightForWidth(double width) const override
    {
        return arrange(width, false);
    }

    ui::Label* title;
    ui::Label* prompt;
    ui::ThemeIcon* icon;
    ui::ImageView* image;
    ui::Label* excerpt;
    ui::Label* name;
    struct Field { ui::Label* caption; ui::Label* value; };
    std::array<Field, 5> fields;

protected:
    void layout() override
    {
        const auto& theme = ui::Theme::current();
        prompt->setColor(theme.disabledText);
        for (auto& field : fields)
            field.caption->setColor(theme.disabledText);
        arrange(geometry().width, true);
    }

private:
    double arrange(double width, bool place) const
    {
        const double inner = std::max(1.0, width - 2 * kMargin);
        double y = kMargin;
        const auto label = [&](ui::Label* view, double gap) {
            if (!view->isVisible())
                return;
            const double h = std::ceil(view->heightForWidth(inner));
            if (place)
                view->setGeometry({kMargin, y, inner, h});
            y += h + gap;
        };
        label(title, 12);
        label(prompt, 0);
        if (icon->isVisible() || image->isVisible()) {
            if (place) {
                icon->setGeometry({(width - 96) / 2, y + (kPreviewHeight - 96) / 2, 96, 96});
                image->setGeometry({kMargin, y, inner, kPreviewHeight});
            }
            y += kPreviewHeight + 12;
        }
        label(excerpt, 12);
        label(name, 14);
        for (const auto& field : fields) {
            label(field.caption, 3);
            label(field.value, 12);
        }
        return y + kMargin;
    }
};

DetailsPane::DetailsPane()
    : m_column(setContent<Column>())
{
    setName("detailsPane");
    updateSelection(nullptr);
}

void DetailsPane::updateSelection(FolderModel* model)
{
    const int count = model ? model->selectionCount() : 0;
    const auto rows = count == 1 ? model->selectedRows() : std::vector<int>();
    const int row = rows.size() == 1 ? rows.front() : -1;
    const FileItemPtr item = row >= 0 ? model->item(row) : nullptr;
    m_column->title->setText(tr("Details Pane"));
    m_column->prompt->setText(count > 1 ? trn("{n} item selected", "{n} items selected", count)
                                        : tr("Select a file to preview"));
    m_column->prompt->setVisible(!item);
    m_column->name->setVisible(bool(item));
    m_column->name->setText(item ? model->displayName(row) : std::string());
    m_column->setField(0, tr("Type:"), item ? model->fileTypeText(row) : std::string());
    m_column->setField(1, tr("Size:"), item && !item->isDir ? model->fileSizeText(row) : std::string());
    m_column->setField(2, tr("Location:"), item ? parentPath(item->path) : std::string());
    m_column->setField(3, tr("Modified:"), item ? dates::detailTime(item->modified) : std::string());
    m_column->setField(4, tr("Created:"), item ? dates::detailTime(item->created) : std::string());

    const bool thumbnail = item && model->showsThumbnail(row);
    updatePreview(item, thumbnail);
    m_column->requestLayout();
    requestLayout();
}

void DetailsPane::updatePreview(const FileItemPtr& item, bool thumbnail)
{
    // Refresh metadata without restarting a thumbnail for a mere sort or
    // folder-size update. A modified file or selection invalidates the preview.
    const bool same = item && m_item && item->url == m_item->url && item->path == m_item->path && item->sameStat(*m_item)
            && item->mimeType == m_item->mimeType && item->iconName == m_item->iconName
            && thumbnail == m_thumbnail;
    if (same || (!item && !m_item)) {
        if (!item) {
            m_column->icon->setVisible(false);
            m_column->image->setVisible(false);
            m_column->excerpt->setVisible(false);
        }
        return;
    }
    m_loading.reset();
    m_textJob.cancel();
    m_item = item;
    m_thumbnail = thumbnail;
    setScrollPosition({0, 0});
    m_column->icon->setVisible(bool(item));
    m_column->image->setVisible(false);
    m_column->image->setImage({});
    m_column->excerpt->setVisible(false);
    m_column->excerpt->setText({});
    if (!item)
        return;

    m_column->icon->setIconName(item->iconName.empty() ? (item->isDir ? "folder" : "unknown") : item->iconName);
    const bool textPreview = item->isFile && item->isLocalFile() && !thumbnails::isOnMount(item->path)
            && base::mime::inherits(item->mimeType, "text/plain");
    if (thumbnail && !textPreview) {
        // One bounded, high-DPI request, independent of resize; use the same
        // cache as the icon grid. The old subscription is dropped on selection.
        constexpr int size = 512;
        const auto show = [this](const ui::Bitmap& bitmap) {
            if (bitmap.isNull())
                return;
            const auto image = bitmap.converted(ui::Bitmap::Format::Argb32Premultiplied);
            m_column->image->setPixels(image.width(), image.height(), reinterpret_cast<const uint32_t*>(image.bits()),
                                       image.stride(), true);
            m_column->image->setVisible(true);
            m_column->icon->setVisible(false);
            m_column->requestLayout();
            requestLayout();
        };
        const auto cached = thumbnails::cached(item->path, item->modified, size, size);
        if (!cached.isNull())
            show(cached);
        else
            m_loading = thumbnails::load(item->path, item->modified, size, size, show);
    } else if (textPreview) {
        // Reuse Quick Look's bounded, encoding-aware text reader off the UI
        // thread. The pane shows only an excerpt, never executes the file.
        m_textJob = base::runInThread([url = item->url] { return describeFile(url); },
                                     [this](PreviewFile file) {
            if (file.kind != PreviewFile::Kind::Text || file.text.empty())
                return;
            if (file.text.size() > 4096) {
                size_t end = 4096;
                while (end > 0 && (static_cast<unsigned char>(file.text[end]) & 0xc0) == 0x80)
                    --end;
                file.text.resize(end);
            }
            m_column->excerpt->setText(std::move(file.text));
            m_column->excerpt->setVisible(true);
            m_column->icon->setVisible(false);
            m_column->requestLayout();
            requestLayout();
        });
    }
}

void DetailsPane::paint(ui::Painter& painter)
{
    painter.fillRect(localRect(), ui::Theme::current().secondBackground);
    painter.fillRect({0, 0, 1 / painter.scale(), geometry().height}, ui::color(ui::ColorId::Separator));
}

} // namespace fm
