#include <QApplication>
#include <QMainWindow>
#include <QSplitter>
#include <QTreeView>
#include <QListView>
#include <QGraphicsView>
#include <QtSvgWidgets/QGraphicsSvgItem>
#include <QtSvg/QSvgRenderer>
#include <QFileSystemModel>
#include <QDir>
#include <QSettings>
#include <QToolBar>
#include <QAction>
#include <QStatusBar>
#include <QLabel>
#include <QMessageBox>
#include <QClipboard>
#include <QMimeData>
#include <QBuffer>
#include <QPainter>
#include <QShortcut>
#include <QFileDialog>
#include <QDirIterator>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QScrollArea>
#include <QFrame>
#include <QSvgWidget>
#include <QTabWidget>
#include <QComboBox>
#include <QMouseEvent>
#include <QStyledItemDelegate>
#include <QPainterPath>
#include <QCache>
#include <QScrollBar>
#include <QScroller> // 添加触屏滚动支持
#include <QScrollerProperties> // 添加触屏滚动属性设置

// SVG预览图标委托
class SvgIconDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    SvgIconDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        if (option.state & QStyle::State_Selected) {
            painter->fillRect(option.rect, option.palette.highlight());
        }

        QString filePath = index.data(QFileSystemModel::FilePathRole).toString();
        QPixmap pixmap = getSvgPixmap(filePath, option.rect.size() - QSize(10, 10));

        // 绘制图标
        QRect iconRect = option.rect;
        iconRect.setSize(QSize(32, 32));
        iconRect.moveCenter(option.rect.center());
        iconRect.moveTop(option.rect.top() + 5);

        painter->setRenderHint(QPainter::Antialiasing);
        painter->setRenderHint(QPainter::SmoothPixmapTransform);

        // 绘制圆角矩形背景
        QPainterPath path;
        path.addRoundedRect(iconRect, 4, 4);
        painter->fillPath(path, QColor(240, 240, 240));
        painter->drawPath(path);

        // 绘制SVG预览
        if (!pixmap.isNull()) {
            QRect pixmapRect = iconRect.adjusted(2, 2, -2, -2);
            painter->drawPixmap(pixmapRect, pixmap);
        }

        // 绘制文件名
        QString fileName = index.data(Qt::DisplayRole).toString();
        QRect textRect = option.rect;
        textRect.setTop(iconRect.bottom() + 5);
        textRect.setHeight(20);

        painter->setPen(option.state & QStyle::State_Selected ? option.palette.highlightedText().color() : option.palette.text().color());
        painter->drawText(textRect, Qt::AlignCenter | Qt::TextWrapAnywhere, fileName);
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        Q_UNUSED(option);
        Q_UNUSED(index);
        return QSize(80, 80); // 固定项大小
    }

private:
    QPixmap getSvgPixmap(const QString &filePath, const QSize &size) const
    {
        static QCache<QString, QPixmap> pixmapCache(100); // 缓存100个预览图

        if (pixmapCache.contains(filePath)) {
            return *pixmapCache.object(filePath);
        }

        QSvgRenderer renderer(filePath);
        if (!renderer.isValid()) {
            return QPixmap();
        }

        QPixmap pixmap(size);
        pixmap.fill(Qt::transparent);

        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);

        // 保持纵横比缩放
        QRectF viewBox = renderer.viewBoxF();
        if (viewBox.isEmpty()) {
            viewBox = QRectF(0, 0, renderer.defaultSize().width(), renderer.defaultSize().height());
        }

        qreal aspectRatio = viewBox.width() / viewBox.height();
        QRectF targetRect(0, 0, size.width(), size.height());

        if (aspectRatio > 1.0) {
            targetRect.setHeight(targetRect.width() / aspectRatio);
            targetRect.moveTop((size.height() - targetRect.height()) / 2);
        } else {
            targetRect.setWidth(targetRect.height() * aspectRatio);
            targetRect.moveLeft((size.width() - targetRect.width()) / 2);
        }

        renderer.render(&painter, targetRect);
        painter.end();

        QPixmap *cachedPixmap = new QPixmap(pixmap);
        pixmapCache.insert(filePath, cachedPixmap);

        return pixmap;
    }
};

class SvgThumbnailWidget : public QFrame
{
    Q_OBJECT

public:
    SvgThumbnailWidget(const QString &filePath, QWidget *parent = nullptr)
        : QFrame(parent), filePath(filePath)
    {
        setFrameStyle(QFrame::Box);
        setLineWidth(1);
        setFixedSize(120, 120);

        QVBoxLayout *layout = new QVBoxLayout(this);
        layout->setSpacing(5);
        layout->setContentsMargins(5, 5, 5, 5);

        // SVG缩略图
        svgWidget = new QSvgWidget(this);
        svgWidget->load(filePath);
        svgWidget->setFixedSize(64, 64);

        // 文件名标签
        QFileInfo fileInfo(filePath);
        fileNameLabel = new QLabel(fileInfo.fileName(), this);
        fileNameLabel->setAlignment(Qt::AlignCenter);
        fileNameLabel->setWordWrap(true);
        fileNameLabel->setMaximumWidth(110);

        layout->addWidget(svgWidget, 0, Qt::AlignCenter);
        layout->addWidget(fileNameLabel);

        setToolTip(fileInfo.fileName());

        // 设置鼠标光标样式
        setCursor(Qt::PointingHandCursor);
    }

    QString getFilePath() const { return filePath; }

signals:
    void clicked();

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            emit clicked();
        }
        QFrame::mousePressEvent(event);
    }

private:
    QString filePath;
    QSvgWidget *svgWidget;
    QLabel *fileNameLabel;
};

class TouchScrollArea : public QScrollArea
{
public:
    explicit TouchScrollArea(QWidget *parent = nullptr) : QScrollArea(parent)
    {
        // 启用触屏手势
        QScroller::grabGesture(this, QScroller::TouchGesture);

        // 配置滚动属性
        QScroller *scroller = QScroller::scroller(this);
        QScrollerProperties properties = scroller->scrollerProperties();

        // 设置滚动参数
        properties.setScrollMetric(QScrollerProperties::DecelerationFactor, 0.2);
        properties.setScrollMetric(QScrollerProperties::MaximumVelocity, 0.5);
        properties.setScrollMetric(QScrollerProperties::OvershootDragResistanceFactor, 0.1);
        properties.setScrollMetric(QScrollerProperties::OvershootScrollDistanceFactor, 0.1);

        scroller->setScrollerProperties(properties);
    }
};

class SvgPreviewGrid : public TouchScrollArea
{
    Q_OBJECT

public:
    explicit SvgPreviewGrid(QWidget *parent = nullptr)
        : TouchScrollArea(parent)
    {
        setWidgetResizable(true);
        setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        container = new QWidget(this);
        gridLayout = new QGridLayout(container);
        gridLayout->setSpacing(15);
        gridLayout->setContentsMargins(15, 15, 15, 15);

        setWidget(container);
    }

    void loadSvgFiles(const QStringList &filePaths)
    {
        clearGrid();

        svgFilePaths = filePaths;
        createThumbnailWidgets();
        arrangeGrid();
    }

    void setThumbnailSize(const QSize &size)
    {
        thumbnailSize = size;
        arrangeGrid();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        TouchScrollArea::resizeEvent(event);
        arrangeGrid();
    }

private slots:
    void onThumbnailClicked()
    {
        SvgThumbnailWidget *thumbnail = qobject_cast<SvgThumbnailWidget*>(sender());
        if (thumbnail) {
            emit fileSelected(thumbnail->getFilePath());
        }
    }

private:
    void clearGrid()
    {
        QLayoutItem *child;
        while ((child = gridLayout->takeAt(0)) != nullptr) {
            delete child->widget();
            delete child;
        }
        thumbnailWidgets.clear();
    }

    void createThumbnailWidgets()
    {
        for (const QString &filePath : svgFilePaths) {
            SvgThumbnailWidget *thumbnail = new SvgThumbnailWidget(filePath, container);
            connect(thumbnail, &SvgThumbnailWidget::clicked, this, &SvgPreviewGrid::onThumbnailClicked);
            thumbnailWidgets.append(thumbnail);
        }
    }

    void arrangeGrid()
    {
        if (thumbnailWidgets.isEmpty()) {
            return;
        }

        // 计算可用宽度
        int availableWidth = width() - gridLayout->contentsMargins().left()
                           - gridLayout->contentsMargins().right()
                           - (verticalScrollBar()->isVisible() ? verticalScrollBar()->width() : 0);

        // 计算每项宽度（缩略图宽度 + 边距）
        int itemWidth = 120 + gridLayout->spacing();

        // 计算列数
        int columns = qMax(1, availableWidth / itemWidth);

        // 重新排列网格
        int row = 0;
        int col = 0;

        for (SvgThumbnailWidget *widget : thumbnailWidgets) {
            gridLayout->addWidget(widget, row, col);

            col++;
            if (col >= columns) {
                col = 0;
                row++;
            }
        }

        container->adjustSize();
    }

signals:
    void fileSelected(const QString &filePath);

private:
    QWidget *container;
    QGridLayout *gridLayout;
    QStringList svgFilePaths;
    QList<SvgThumbnailWidget*> thumbnailWidgets;
    QSize thumbnailSize = QSize(64, 64);
};

class TouchGraphicsView : public QGraphicsView
{
public:
    explicit TouchGraphicsView(QGraphicsScene *scene, QWidget *parent = nullptr)
        : QGraphicsView(scene, parent)
    {
        // 启用触屏手势
        QScroller::grabGesture(this, QScroller::TouchGesture);

        // 配置滚动属性
        QScroller *scroller = QScroller::scroller(this);
        QScrollerProperties properties = scroller->scrollerProperties();

        // 设置滚动参数
        properties.setScrollMetric(QScrollerProperties::DecelerationFactor, 0.2);
        properties.setScrollMetric(QScrollerProperties::MaximumVelocity, 0.5);
        properties.setScrollMetric(QScrollerProperties::OvershootDragResistanceFactor, 0.1);
        properties.setScrollMetric(QScrollerProperties::OvershootScrollDistanceFactor, 0.1);

        scroller->setScrollerProperties(properties);

        setDragMode(QGraphicsView::ScrollHandDrag);
        setRenderHint(QPainter::Antialiasing);
        setRenderHint(QPainter::SmoothPixmapTransform);
    }
};

class TouchListView : public QListView
{
public:
    explicit TouchListView(QWidget *parent = nullptr) : QListView(parent)
    {
        // 启用触屏手势
        QScroller::grabGesture(this, QScroller::TouchGesture);

        // 配置滚动属性
        QScroller *scroller = QScroller::scroller(this);
        QScrollerProperties properties = scroller->scrollerProperties();

        // 设置滚动参数
        properties.setScrollMetric(QScrollerProperties::DecelerationFactor, 0.2);
        properties.setScrollMetric(QScrollerProperties::MaximumVelocity, 0.5);
        properties.setScrollMetric(QScrollerProperties::OvershootDragResistanceFactor, 0.1);
        properties.setScrollMetric(QScrollerProperties::OvershootScrollDistanceFactor, 0.1);

        scroller->setScrollerProperties(properties);
    }
};

class SvgBrowser : public QMainWindow
{
    Q_OBJECT

public:
    SvgBrowser(QWidget *parent = nullptr) : QMainWindow(parent), currentSvgItem(nullptr)
    {
        setupUi();
        setupConnections();
        setupShortcuts();
        loadSettings();
    }

    ~SvgBrowser()
    {
        saveSettings();
    }

private slots:
    void onSelectDirectory()
    {
        QString dirPath = QFileDialog::getExistingDirectory(
            this,
            tr("选择目录"),
            QDir::currentPath(),
            QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
        );

        if (!dirPath.isEmpty()) {
            loadSvgFilesFromDirectory(dirPath);
            statusBar()->showMessage(tr("已打开目录: %1").arg(dirPath));
        }
    }

    void onFileSelected(const QString &filePath)
    {
        loadSvg(filePath);
        currentSvgPath = filePath;
    }

    void onListViewFileSelected(const QModelIndex &index)
    {
        if (!index.isValid())
            return;

        QString filePath = fileModel->filePath(index);
        loadSvg(filePath);
        currentSvgPath = filePath;
    }

    void zoomIn()
    {
        graphicsView->scale(1.2, 1.2);
        updateZoomLabel();
    }

    void zoomOut()
    {
        graphicsView->scale(1/1.2, 1/1.2);
        updateZoomLabel();
    }

    void resetZoom()
    {
        graphicsView->resetTransform();
        updateZoomLabel();
    }

    void copySvg()
    {
        if (currentSvgPath.isEmpty()) {
            statusBar()->showMessage(tr("没有可复制的SVG图片"));
            return;
        }

        QFile file(currentSvgPath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QByteArray svgData = file.readAll();
            file.close();

            QMimeData *mimeData = new QMimeData();
            mimeData->setData("image/svg+xml", svgData);

            if (currentSvgItem) {
                QPixmap pixmap(currentSvgItem->boundingRect().size().toSize());
                pixmap.fill(Qt::transparent);

                QPainter painter(&pixmap);
                currentSvgItem->renderer()->render(&painter, currentSvgItem->boundingRect());
                painter.end();

                mimeData->setImageData(pixmap.toImage());
            }

            QApplication::clipboard()->setMimeData(mimeData);
            statusBar()->showMessage(tr("已复制SVG图片: %1").arg(QFileInfo(currentSvgPath).fileName()));
        } else {
            statusBar()->showMessage(tr("无法读取SVG文件: %1").arg(currentSvgPath));
        }
    }

    void onViewModeChanged(int index)
    {
        tabWidget->setCurrentIndex(index);
    }

private:
    void setupUi()
    {
        // 创建主分割器
        QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
        setCentralWidget(splitter);

        // 创建左侧面板
        QWidget *leftPanel = new QWidget(splitter);
        QVBoxLayout *leftLayout = new QVBoxLayout(leftPanel);

        // 目录选择按钮
        QPushButton *selectDirButton = new QPushButton(tr("选择目录"), leftPanel);
        leftLayout->addWidget(selectDirButton);

        // 当前目录标签
        currentDirLabel = new QLabel(tr("未选择目录"), leftPanel);
        currentDirLabel->setWordWrap(true);
        currentDirLabel->setMaximumHeight(40);
        leftLayout->addWidget(currentDirLabel);

        // 视图模式选择
        QHBoxLayout *viewModeLayout = new QHBoxLayout();
        QLabel *viewModeLabel = new QLabel(tr("视图模式:"), leftPanel);
        viewModeCombo = new QComboBox(leftPanel);
        viewModeCombo->addItem(tr("列表视图"));
        viewModeCombo->addItem(tr("网格视图"));
        viewModeLayout->addWidget(viewModeLabel);
        viewModeLayout->addWidget(viewModeCombo);
        leftLayout->addLayout(viewModeLayout);


        // 创建标签页容器
        tabWidget = new QTabWidget(leftPanel);
        tabWidget->tabBar()->hide(); // 隐藏标签页头

        // 列表视图
        fileModel = new QFileSystemModel(this);
        fileModel->setFilter(QDir::Files);
        QStringList filters;
        filters << "*.svg";
        fileModel->setNameFilters(filters);
        fileModel->setNameFilterDisables(false);

        fileList = new TouchListView(tabWidget); // 使用支持触屏的列表视图
        fileList->setModel(fileModel);
        fileList->setViewMode(QListView::IconMode);
        fileList->setResizeMode(QListView::Adjust);
        fileList->setMovement(QListView::Static);
        fileList->setSpacing(10);
        fileList->setItemDelegate(new SvgIconDelegate(this)); // 设置自定义委托

        tabWidget->addTab(fileList, tr("列表"));

        // 网格视图
        previewGrid = new SvgPreviewGrid(tabWidget);
        tabWidget->addTab(previewGrid, tr("网格"));

        leftLayout->addWidget(tabWidget);

        // 创建右侧SVG预览区域
        graphicsScene = new QGraphicsScene(this);
        graphicsView = new TouchGraphicsView(graphicsScene, splitter); // 使用支持触屏的图形视图

        // 设置分割器比例
        QList<int> sizes;
        sizes << 300 << 700;
        splitter->setSizes(sizes);

        // 创建工具栏
        QToolBar *toolBar = new QToolBar(this);
        addToolBar(toolBar);

        QAction *openAction = toolBar->addAction(tr("打开目录"));
        toolBar->addSeparator();

        QAction *zoomInAction = toolBar->addAction(tr("放大"));
        QAction *zoomOutAction = toolBar->addAction(tr("缩小"));
        QAction *resetZoomAction = toolBar->addAction(tr("重置缩放"));
        toolBar->addSeparator();

        QAction *copyAction = toolBar->addAction(tr("复制"));

        // 创建状态栏
        zoomLabel = new QLabel(this);
        statusBar()->addPermanentWidget(zoomLabel);
        updateZoomLabel();

        setWindowTitle(tr("SVG 浏览器"));
        resize(1200, 800);
    }

    void setupConnections()
    {
        connect(fileList, &QListView::clicked, this, &SvgBrowser::onListViewFileSelected);
        connect(previewGrid, &SvgPreviewGrid::fileSelected, this, &SvgBrowser::onFileSelected);

        // 找到按钮和动作的连接
        QList<QPushButton*> buttons = findChildren<QPushButton*>();
        for (QPushButton *button : buttons) {
            if (button->text() == tr("选择目录")) {
                connect(button, &QPushButton::clicked, this, &SvgBrowser::onSelectDirectory);
            }
        }

        QList<QAction*> actions = findChildren<QAction*>();
        for (QAction *action : actions) {
            if (action->text() == tr("打开目录")) {
                connect(action, &QAction::triggered, this, &SvgBrowser::onSelectDirectory);
            } else if (action->text() == tr("放大")) {
                connect(action, &QAction::triggered, this, &SvgBrowser::zoomIn);
            } else if (action->text() == tr("缩小")) {
                connect(action, &QAction::triggered, this, &SvgBrowser::zoomOut);
            } else if (action->text() == tr("重置缩放")) {
                connect(action, &QAction::triggered, this, &SvgBrowser::resetZoom);
            } else if (action->text() == tr("复制")) {
                connect(action, &QAction::triggered, this, &SvgBrowser::copySvg);
            }
        }

        connect(viewModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, &SvgBrowser::onViewModeChanged);
    }

    void setupShortcuts()
    {
        QShortcut *copyShortcut = new QShortcut(QKeySequence::Copy, this);
        connect(copyShortcut, &QShortcut::activated, this, &SvgBrowser::copySvg);
    }

    void loadSvgFilesFromDirectory(const QString &dirPath)
    {
        // 设置文件模型
        fileModel->setRootPath(dirPath);
        fileList->setRootIndex(fileModel->index(dirPath));

        // 更新当前目录标签
        currentDirLabel->setText(tr("当前目录: %1").arg(dirPath));

        // 获取SVG文件列表
        QStringList svgFiles;
        QDirIterator it(dirPath, QStringList() << "*.svg", QDir::Files);
        while (it.hasNext()) {
            svgFiles.append(it.next());
        }

        // 加载到网格视图
        previewGrid->loadSvgFiles(svgFiles);

        statusBar()->showMessage(tr("找到 %1 个SVG文件").arg(svgFiles.count()));
    }

    void loadSvg(const QString &filePath)
    {
        graphicsScene->clear();
        currentSvgItem = nullptr;

        QGraphicsSvgItem *svgItem = new QGraphicsSvgItem(filePath);
        if (svgItem->renderer()->isValid()) {
            currentSvgItem = svgItem;
            graphicsScene->addItem(svgItem);
            graphicsScene->setSceneRect(svgItem->boundingRect());
            graphicsView->resetTransform();
            statusBar()->showMessage(tr("已加载: %1").arg(filePath));
        } else {
            delete svgItem;
            QMessageBox::warning(this, tr("错误"), tr("无法加载 SVG 文件: %1").arg(filePath));
            statusBar()->showMessage(tr("加载失败: %1").arg(filePath));
        }

        updateZoomLabel();
    }

    void updateZoomLabel()
    {
        QTransform transform = graphicsView->transform();
        qreal scale = transform.m11();
        zoomLabel->setText(tr("缩放: %1%").arg(qRound(scale * 100)));
    }

    void loadSettings()
    {
        QSettings settings("MyCompany", "SvgBrowser");
        restoreGeometry(settings.value("geometry").toByteArray());
        restoreState(settings.value("windowState").toByteArray());
    }

    void saveSettings()
    {
        QSettings settings("MyCompany", "SvgBrowser");
        settings.setValue("geometry", saveGeometry());
        settings.setValue("windowState", saveState());
    }

    // 成员变量
    QFileSystemModel *fileModel;
    TouchListView *fileList;
    SvgPreviewGrid *previewGrid;
    QGraphicsScene *graphicsScene;
    TouchGraphicsView *graphicsView;
    QLabel *zoomLabel;
    QLabel *currentDirLabel;
    QComboBox *viewModeCombo;
    QTabWidget *tabWidget;
    QGraphicsSvgItem *currentSvgItem;
    QString currentSvgPath;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    app.setApplicationName("SVG Browser");
    app.setApplicationVersion("2.0");
    app.setOrganizationName("MyCompany");

    // 启用触屏支持
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    
    SvgBrowser browser;
    browser.show();
    
    return app.exec();
}

#include "main.moc"