#ifndef PINNEDCHECKDELEGATE_H
#define PINNEDCHECKDELEGATE_H

#include <QApplication>
#include <QPainter>
#include <QStyledItemDelegate>

/*
 * Item delegate for checkable lists that scroll sideways: the text moves with the horizontal
 * scroll bar while the check box stays at the left edge of the list.
 */
class PinnedCheckDelegate : public QStyledItemDelegate
{
public:
    explicit PinnedCheckDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QWidget *widget = opt.widget;
        QStyle *style = widget ? widget->style() : QApplication::style();

        //background, selection and hover highlight
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, widget);

        QStyleOptionViewItem pinned = opt;
        pinned.rect.moveLeft(0); //viewport coordinates, whatever the scroll position
        const QRect checkRect = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &pinned, widget);
        const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, widget);
        const int pinnedWidth = checkRect.right() + 1;
        const int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, widget) + 1;

        //the text, clipped so that it slides under the check box
        painter->save();
        painter->setClipRect(QRect(pinnedWidth, opt.rect.top(), opt.rect.right() - pinnedWidth + 1, opt.rect.height()),
                             Qt::IntersectClip);
        painter->setFont(opt.font);
        const bool selected = opt.state & QStyle::State_Selected;
        const bool active = opt.state & QStyle::State_Active;
        painter->setPen(opt.palette.color(active ? QPalette::Active : QPalette::Inactive,
                                          (selected && active) ? QPalette::HighlightedText : QPalette::Text));
        painter->drawText(textRect.adjusted(margin, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, opt.text);
        painter->restore();

        if (opt.features & QStyleOptionViewItem::HasCheckIndicator)
        {
            QStyleOptionViewItem check = pinned;
            check.rect = checkRect;
            check.state &= ~QStyle::State_HasFocus;
            check.state |= (opt.checkState == Qt::Checked) ? QStyle::State_On : QStyle::State_Off;
            style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &check, painter, widget);
        }
    }

protected:
    //clicks must be tested against the place where the check box is drawn
    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override
    {
        QStyleOptionViewItem pinned = option;
        pinned.rect.moveLeft(0);
        return QStyledItemDelegate::editorEvent(event, model, pinned, index);
    }
};

#endif // PINNEDCHECKDELEGATE_H
