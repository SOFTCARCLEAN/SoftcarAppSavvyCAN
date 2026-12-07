#include "temporalgraphwindow.h"
#include "ui_temporalgraphwindow.h"
#include "helpwindow.h"
#include "mainwindow.h"

//narrowest time window (in seconds) used by autoscroll when there is only little data yet
static const double MIN_FOLLOW_SPAN = 10.0;

QString HexTicker::getTickLabel (double tick, const QLocale& locale, QChar formatChar, int precision)
{
    Q_UNUSED(formatChar);
    Q_UNUSED(precision);
    Q_UNUSED(locale);
    int valu = static_cast<int>(tick);
    //qDebug() << valu;
    return "0x" + QString::number(valu, 16).toUpper().rightJustified(3,'0');
}

TemporalGraphWindow::TemporalGraphWindow(const QVector<CANFrame> *frames, QWidget *parent) :
    QDialog(parent),
    ui(new Ui::TemporalGraphWindow)
{
    ui->setupUi(this);

    graph = nullptr;
    plottedFrames = 0;
    xminval = xmaxval = yminval = ymaxval = 0.0;

    followGraphEnd = QSettings().value("Temporal/AutoScroll", true).toBool();
    ui->cbAutoScroll->setChecked(followGraphEnd);
    connect(ui->cbAutoScroll, &QCheckBox::toggled, this, &TemporalGraphWindow::setFollowMode);

    setWindowFlags(Qt::Window);

    readSettings();

    modelFrames = frames;

    ui->graphingView->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom | QCP::iSelectAxes);

    ui->graphingView->xAxis->setRange(0, 8);
    ui->graphingView->yAxis->setRange(0, 255);
    ui->graphingView->axisRect()->setupFullAxesBox();


    ui->graphingView->xAxis->setLabel("Elapsed Time");
    ui->graphingView->yAxis->setLabel("ID");
    ui->graphingView->xAxis->setNumberFormat("f");
    ui->graphingView->xAxis->setNumberPrecision(6);

    HexTicker *tick = new HexTicker;
    QSharedPointer<QCPAxisTicker> sharedTicker(tick);
    tick->setTickCount(10);
    ui->graphingView->yAxis->setTicker(sharedTicker);

    // connect slot that ties some axis selections together (especially opposite axes):
    connect(ui->graphingView, SIGNAL(selectionChangedByUser()), this, SLOT(selectionChanged()));
    connect(ui->graphingView, SIGNAL(mousePress(QMouseEvent*)), this, SLOT(mousePress()));
    connect(ui->graphingView, SIGNAL(mouseWheel(QWheelEvent*)), this, SLOT(mouseWheel()));
    connect(MainWindow::getReference(), SIGNAL(framesUpdated(int)), this, SLOT(updatedFrames(int)));
    // make bottom and left axes transfer their ranges to top and right axes:
    connect(ui->graphingView->xAxis, SIGNAL(rangeChanged(QCPRange)), ui->graphingView->xAxis2, SLOT(setRange(QCPRange)));
    connect(ui->graphingView->yAxis, SIGNAL(rangeChanged(QCPRange)), ui->graphingView->yAxis2, SLOT(setRange(QCPRange)));

    if (useOpenGL)
    {
        ui->graphingView->setAntialiasedElements(QCP::aeAll);
        //ui->graphingView->setNoAntialiasingOnDrag(true);
        ui->graphingView->setOpenGl(true);
    }
    else
    {
        ui->graphingView->setOpenGl(false);
        ui->graphingView->setAntialiasedElements(QCP::aeNone);
    }
}

TemporalGraphWindow::~TemporalGraphWindow()
{
    delete ui;
}

void TemporalGraphWindow::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    installEventFilter(this);
    readSettings();
    generateGraph();
    ui->graphingView->replot();
}

void TemporalGraphWindow::closeEvent(QCloseEvent *event)
{
    Q_UNUSED(event);
    removeEventFilter(this);
    writeSettings();
}

void TemporalGraphWindow::readSettings()
{
    QSettings settings;
    if (settings.value("Main/SaveRestorePositions", false).toBool())
    {
        resize(settings.value("Temporal/WindowSize", QSize(800, 600)).toSize());
        move(Utility::constrainedWindowPos(settings.value("Temporal/WindowPos", QPoint(50, 50)).toPoint()));
    }
    useOpenGL = settings.value("Main/UseOpenGL", false).toBool();
}

void TemporalGraphWindow::writeSettings()
{
    QSettings settings;

    if (settings.value("Main/SaveRestorePositions", false).toBool())
    {
        settings.setValue("Temporal/WindowSize", size());
        settings.setValue("Temporal/WindowPos", pos());
    }
}

void TemporalGraphWindow::updatedFrames(int numFrames)
{
    //-1 is sent when frames are cleared but also after a file load, -2 for an all new set of frames.
    //In each case start over from whatever is in the list now.
    if (numFrames == -1 || numFrames == -2)
    {
        clearPlot();
        generateGraph();
        ui->graphingView->replot();
    }
    else //just got some new frames
    {
        appendNewFrames();
    }
}

void TemporalGraphWindow::clearPlot()
{
    ui->graphingView->clearPlottables(); //deletes the graph and the color map
    graph = nullptr;
    plottedFrames = 0;
}

void TemporalGraphWindow::createScatterGraph()
{
    graph = ui->graphingView->addGraph();
    graph->setLineStyle(QCPGraph::lsNone); //no lines
    graph->setScatterStyle(QCPScatterStyle::ssCircle);
    QPen graphPen;
    graphPen.setColor(Qt::blue);
    graphPen.setWidth(2);
    graph->setPen(graphPen);
}

//Only counts what is not plotted yet. The number sent with the signal is not usable here
//because modelFrames can be the filtered list, which grows more slowly.
void TemporalGraphWindow::appendNewFrames()
{
    const int frameCount = modelFrames->count();
    if (frameCount < plottedFrames) clearPlot(); //the list shrunk, start over
    if (frameCount == plottedFrames) return;

    const bool firstData = (graph == nullptr);
    if (firstData) createScatterGraph();

    const double oldYMin = yminval, oldYMax = ymaxval;
    QVector<double> x, y;
    x.reserve(frameCount - plottedFrames);
    y.reserve(frameCount - plottedFrames);

    for (int i = plottedFrames; i < frameCount; i++)
    {
        const double time = modelFrames->at(i).timeStamp().microSeconds() / 1000000.0;
        const double id = modelFrames->at(i).frameId();
        x.append(time);
        y.append(id);

        if (firstData && i == plottedFrames)
        {
            xminval = xmaxval = time;
            yminval = ymaxval = id;
        }
        else
        {
            xminval = qMin(xminval, time);
            xmaxval = qMax(xmaxval, time);
            yminval = qMin(yminval, id);
            ymaxval = qMax(ymaxval, id);
        }
    }

    graph->addData(x, y);
    plottedFrames = frameCount;

    if (firstData)
    {
        ui->graphingView->xAxis->setRange(xminval, xminval + MIN_FOLLOW_SPAN);
        ui->graphingView->yAxis->setRange(yminval - 16, ymaxval + 16);
    }

    if (followGraphEnd)
    {
        //make room for an ID outside of everything seen so far
        if (!firstData && (yminval < oldYMin || ymaxval > oldYMax))
            ui->graphingView->yAxis->setRange(ui->graphingView->yAxis->range().expanded(QCPRange(yminval, ymaxval)));
        scrollToGraphEnd();
    }

    ui->graphingView->replot();
}

void TemporalGraphWindow::setFollowMode(bool enabled)
{
    followGraphEnd = enabled;
    QSettings().setValue("Temporal/AutoScroll", enabled);

    if (enabled)
    {
        scrollToGraphEnd();
        ui->graphingView->replot();
    }
}

//keep the current X span but move its end to the newest frame
void TemporalGraphWindow::scrollToGraphEnd()
{
    if (!graph) return;

    double size = ui->graphingView->xAxis->range().size();
    ui->graphingView->xAxis->setRange(xmaxval - size, xmaxval);
}

void TemporalGraphWindow::generateGraph()
{
    if (modelFrames->count() == 0) return;

    ui->graphingView->clearGraphs();
    ui->graphingView->clearPlottables();

    qDebug() << "Regenerating the graph";
    createScatterGraph();

    QVector<double> x, y;
    int frameCount = modelFrames->count();

    x.reserve(frameCount);
    y.reserve(frameCount);

    xminval = xmaxval = modelFrames->at(0).timeStamp().microSeconds() / 1000000.0;
    yminval = ymaxval = modelFrames->at(0).frameId();

    for (int i = 0; i < frameCount; i++)
    {
        x.append(modelFrames->at(i).timeStamp().microSeconds() / 1000000.0);
        y.append(modelFrames->at(i).frameId());
        if (x[i] > xmaxval) xmaxval = x[i];
        if (x[i] < xminval) xminval = x[i];
        if (y[i] > ymaxval) ymaxval = y[i];
        if (y[i] < yminval) yminval = y[i];
    }

    graph->setData(x,y);
    plottedFrames = frameCount;

    qDebug() << "xmin: " << xminval;
    qDebug() << "xmax: " << xmaxval;
    qDebug() << "ymin: " << yminval;
    qDebug() << "ymax: " << ymaxval;

    ui->graphingView->xAxis->setRange(xminval, xmaxval);
    ui->graphingView->yAxis->setRange(yminval, ymaxval);
    ui->graphingView->axisRect()->setupFullAxesBox();

    ui->graphingView->replot();


    QCPColorMap *colorMap = new QCPColorMap(ui->graphingView->xAxis, ui->graphingView->yAxis);

    int ySize = static_cast<int>(ymaxval - yminval) / 30 + 1;
    int xSize = static_cast<int>((xmaxval - xminval) * 4.0) + 1;
    colorMap->data()->setSize(xSize, ySize);
    colorMap->data()->setRange(QCPRange(xminval, xmaxval), QCPRange(yminval, ymaxval));
    for (int x = 0; x < xSize; ++x)
    {
      for (int y = 0; y < ySize; ++y)
      {
        colorMap->data()->setAlpha(x, y, 180);
        colorMap->data()->setCell(x, y, 0.0);
      }
    }

    for (int i = 0; i < frameCount; i++)
    {
        int x = static_cast<int>(((modelFrames->at(i).timeStamp().microSeconds() / 1000000.0) - xminval) * 4.0);
        int y = static_cast<int>(modelFrames->at(i).frameId() - yminval) / 30;
        double val = colorMap->data()->cell(x, y);
        double inc;
        inc = 1 / (val + 1); //logarithmic decay
        inc = inc * inc; //square the increment to make it even more stark
        val = val + inc;
        qDebug() << "X: " << x << " Y: " << y << "Val: " << val;
        colorMap->data()->setCell(x, y, val);
    }

    colorMap->setGradient(QCPColorGradient::gpJet);
    colorMap->rescaleDataRange(true);
    ui->graphingView->rescaleAxes();
    if (followGraphEnd && ui->graphingView->xAxis->range().size() < MIN_FOLLOW_SPAN)
        ui->graphingView->xAxis->setRange(xmaxval - MIN_FOLLOW_SPAN, xmaxval);
    ui->graphingView->replot();
}

void TemporalGraphWindow::selectionChanged()
{
  /*
   normally, axis base line, axis tick labels and axis labels are selectable separately, but we want
   the user only to be able to select the axis as a whole, so we tie the selected states of the tick labels
   and the axis base line together. However, the axis label shall be selectable individually.

   The selection state of the left and right axes shall be synchronized as well as the state of the
   bottom and top axes.

   Further, we want to synchronize the selection of the graphs with the selection state of the respective
   legend item belonging to that graph. So the user can select a graph by either clicking on the graph itself
   or on its legend item.
  */

    qDebug() << "SelectionChanged";

  // make top and bottom axes be selected synchronously, and handle axis and tick labels as one selectable object:
  if (ui->graphingView->xAxis->selectedParts().testFlag(QCPAxis::spAxis) || ui->graphingView->xAxis->selectedParts().testFlag(QCPAxis::spTickLabels) ||
      ui->graphingView->xAxis2->selectedParts().testFlag(QCPAxis::spAxis) || ui->graphingView->xAxis2->selectedParts().testFlag(QCPAxis::spTickLabels))
  {
    ui->graphingView->xAxis2->setSelectedParts(QCPAxis::spAxis|QCPAxis::spTickLabels);
    ui->graphingView->xAxis->setSelectedParts(QCPAxis::spAxis|QCPAxis::spTickLabels);
  }
  // make left and right axes be selected synchronously, and handle axis and tick labels as one selectable object:
  if (ui->graphingView->yAxis->selectedParts().testFlag(QCPAxis::spAxis) || ui->graphingView->yAxis->selectedParts().testFlag(QCPAxis::spTickLabels) ||
      ui->graphingView->yAxis2->selectedParts().testFlag(QCPAxis::spAxis) || ui->graphingView->yAxis2->selectedParts().testFlag(QCPAxis::spTickLabels))
  {
    ui->graphingView->yAxis2->setSelectedParts(QCPAxis::spAxis|QCPAxis::spTickLabels);
    ui->graphingView->yAxis->setSelectedParts(QCPAxis::spAxis|QCPAxis::spTickLabels);
  }
}

void TemporalGraphWindow::mousePress()
{
  // if an axis is selected, only allow the direction of that axis to be dragged
  // if no axis is selected, both directions may be dragged

  if (ui->graphingView->xAxis->selectedParts().testFlag(QCPAxis::spAxis))
  {
    ui->graphingView->axisRect()->setRangeDrag(ui->graphingView->xAxis->orientation());
  }
  else if (ui->graphingView->yAxis->selectedParts().testFlag(QCPAxis::spAxis))
  {
    ui->graphingView->axisRect()->setRangeDrag(ui->graphingView->yAxis->orientation());
  }
  else
  {
    ui->graphingView->axisRect()->setRangeDrag(Qt::Horizontal|Qt::Vertical);
  }
}

void TemporalGraphWindow::mouseWheel()
{
   qDebug() << "Mouse WHeel";
  // if an axis is selected, only allow the direction of that axis to be zoomed
  // if no axis is selected, both directions may be zoomed

  if (ui->graphingView->xAxis->selectedParts().testFlag(QCPAxis::spAxis))
    ui->graphingView->axisRect()->setRangeZoom(ui->graphingView->xAxis->orientation());
  else if (ui->graphingView->yAxis->selectedParts().testFlag(QCPAxis::spAxis))
    ui->graphingView->axisRect()->setRangeZoom(ui->graphingView->yAxis->orientation());
  else
    ui->graphingView->axisRect()->setRangeZoom(Qt::Horizontal|Qt::Vertical);
}

bool TemporalGraphWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyRelease) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        switch (keyEvent->key())
        {
        case Qt::Key_Plus:
            zoomIn();
            break;
        case Qt::Key_Minus:
            zoomOut();
            break;
        case Qt::Key_R:
            resetView();
            break;
        case Qt::Key_F1:
            HelpWindow::getRef()->showHelp("temporalwindow.md");
            break;
        }
        return true;
    }  else {
        // standard event processing
        return QObject::eventFilter(obj, event);
    }

    return false;
}

void TemporalGraphWindow::resetView()
{
    ui->graphingView->xAxis->setRange(xminval, xmaxval);
    ui->graphingView->yAxis->setRange(yminval, ymaxval);
    ui->graphingView->axisRect()->setupFullAxesBox();

    ui->graphingView->replot();
}

void TemporalGraphWindow::zoomIn()
{
    QCPRange xrange = ui->graphingView->xAxis->range();
    QCPRange yrange = ui->graphingView->yAxis->range();
    if (ui->graphingView->xAxis->selectedParts().testFlag(QCPAxis::spAxis))
    {
        ui->graphingView->xAxis->scaleRange(0.666, xrange.center());
    }

    else if (ui->graphingView->yAxis->selectedParts().testFlag(QCPAxis::spAxis))
    {
        ui->graphingView->yAxis->scaleRange(0.666, yrange.center());
    }
    else
    {
        ui->graphingView->xAxis->scaleRange(0.666, xrange.center());
        ui->graphingView->yAxis->scaleRange(0.666, yrange.center());
    }
    ui->graphingView->replot();
}

void TemporalGraphWindow::zoomOut()
{
    QCPRange xrange = ui->graphingView->xAxis->range();
    QCPRange yrange = ui->graphingView->yAxis->range();
    if (ui->graphingView->xAxis->selectedParts().testFlag(QCPAxis::spAxis))
    {
        ui->graphingView->xAxis->scaleRange(1.5, xrange.center());
    }

    else if (ui->graphingView->yAxis->selectedParts().testFlag(QCPAxis::spAxis))
    {
        ui->graphingView->yAxis->scaleRange(1.5, yrange.center());
    }
    else
    {
        ui->graphingView->xAxis->scaleRange(1.5, xrange.center());
        ui->graphingView->yAxis->scaleRange(1.5, yrange.center());
    }
    ui->graphingView->replot();
}

