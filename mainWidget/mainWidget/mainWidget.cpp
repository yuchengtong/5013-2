#pragma execution_character_set("utf-8")
#include "mainWidget.h"
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QTabBar>
#include <QTabWidget>
#include <QPushButton>
#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>
#include <QGraphicsView>
#include <QBrush>
#include <QLinearGradient>
#include <QPen>
#include <QtCharts>
#include <QLineSeries>
#include <QBarSeries>
#include <QtCharts/qchartview.h>
#include <QFileDialog>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QDebug>
#include <QMenuBar>
#include <QToolBar>
#include <QShowEvent>
#include <QProgressDialog>
#include <QThread>
#include <QApplication>
#include <atomic>
#include <Standard_Failure.hxx>
#include "xlsxdocument.h"

#include <AIS_Shape.hxx>
#include <STEPControl_Reader.hxx>
#include <Prs3d_LineAspect.hxx>
#include <V3d_View.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRepMesh_Context.hxx>  
#include <BRepBndLib.hxx>
#include <StlAPI_Reader.hxx>
#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <Quantity_Color.hxx>

#include "GFImportModelWidget.h"
#include "GFLogWidget.h"
#include "DatabaseWidget.h"
#include "OccView.h"
#include "GFTreeModelWidget.h"
#include "ModelDataManager.h"
#include "ProgressDialog.h"
#include "GeometryImportWorker.h"

#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopExp_Explorer.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <TopoDS.hxx>
#include <BRep_Tool.hxx>

namespace {

struct OvenLoadState
{
	std::atomic<int> phase{ 0 };
	int shown = 0;
	TopoDS_Shape shape;
	QString error;
};

void configureOvenProgress(QProgressDialog* progress)
{
	progress->setWindowTitle(QStringLiteral("\u8f6f\u4ef6\u6b63\u5728\u542f\u52a8"));
	progress->setLabelText(QStringLiteral("\u8f6f\u4ef6\u6b63\u5728\u542f\u52a8..."));
	progress->setCancelButton(nullptr);
	progress->setRange(0, 100);
	progress->setValue(2);
	progress->setMinimumDuration(0);
	progress->setWindowModality(Qt::ApplicationModal);
	progress->setAutoClose(false);
	progress->setAutoReset(false);
	progress->setFixedSize(480, 140);
	progress->setWindowFlag(Qt::WindowCloseButtonHint, false);
}

}

mainWidget* mainWidget::createWithOvenProgress(QWidget* host)
{
	auto* progress = new QProgressDialog(host);
	configureOvenProgress(progress);
	progress->show();
	QApplication::processEvents();

	auto* window = new mainWidget();
	window->startOvenLoad(progress);
	return window;
}

void mainWidget::startOvenLoad(QProgressDialog* progress)
{
	const QString brepPath = GFImportModelWidget::LocateOvenStepFile();
	if (brepPath.isEmpty()) {
		failOvenLoad(progress, QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25\uff1a\u672a\u627e\u5230\u6a21\u578b\u6587\u4ef6"));
		return;
	}

	progress->setValue(6);
	progress->setLabelText(QStringLiteral("\u8f6f\u4ef6\u6b63\u5728\u542f\u52a8..."));
	QApplication::processEvents();

	auto* state = new OvenLoadState();
	auto* thread = QThread::create([state, brepPath]() {
		try {
			QString error;
			TopoDS_Shape shape;
			const bool ok = GFImportModelWidget::ReadOvenShape(brepPath, shape, error, &state->phase);
			if (!ok)
				state->error = error;
			else
				state->shape = shape;
		}
		catch (const Standard_Failure& failure) {
			state->error = QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25: %1").arg(failure.GetMessageString());
		}
		catch (...) {
			state->error = QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25");
		}
		state->phase.store(3);
	});

	auto* timer = new QTimer(progress);
	connect(timer, &QTimer::timeout, this, [progress, state]() {
		const int phase = state->phase.load();
		const int cap = (phase <= 1) ? 68 : 96;
		if (state->shown < cap) {
			const int gap = cap - state->shown;
			state->shown += qMax(1, gap / 18);
			if (state->shown >= cap)
				state->shown = cap - 1;
			progress->setValue(state->shown);
		}
	});
	timer->start(100);

	connect(thread, &QThread::finished, this, [this, progress, state, timer, thread]() {
		if (progress->property("ovenHandled").toBool())
			return;
		progress->setProperty("ovenHandled", true);
		timer->stop();
		timer->deleteLater();
		thread->deleteLater();

		if (!state->error.isEmpty() || state->shape.IsNull()) {
			const QString error = state->error.isEmpty()
				? QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25")
				: state->error;
			delete state;
			failOvenLoad(progress, error);
			return;
		}

		if (m_importModelWid)
			m_importModelWid->SetOvenShape(state->shape);

		progress->setValue(98);
		progress->setLabelText(QStringLiteral("\u8f6f\u4ef6\u6b63\u5728\u542f\u52a8..."));
		QApplication::processEvents();

		setWindowOpacity(0);
		showMaximized();
		QApplication::processEvents();

		revealAfterOvenDisplayed(progress, state, 0);
	});

	thread->start();
}

void mainWidget::failOvenLoad(QProgressDialog* progress, const QString& error)
{
	progress->setLabelText(error);
	progress->setCancelButtonText(QStringLiteral("\u5173\u95ed"));
	progress->setWindowFlag(Qt::WindowCloseButtonHint, true);
	connect(progress, &QProgressDialog::canceled, this, [this, progress]() {
		progress->deleteLater();
		deleteLater();
	});
}

void mainWidget::revealAfterOvenDisplayed(QProgressDialog* progress, void* statePtr, int ticks)
{
	auto* state = static_cast<OvenLoadState*>(statePtr);
	const bool displayed = m_importModelWid && !m_importModelWid->GetOvenPresentation().IsNull();
	if (!displayed && ticks < 200) {
		QTimer::singleShot(50, this, [this, progress, state, ticks]() {
			revealAfterOvenDisplayed(progress, state, ticks + 1);
		});
		return;
	}

	if (!displayed) {
		delete state;
		setWindowOpacity(1);
		hide();
		failOvenLoad(progress, QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25"));
		return;
	}

	progress->setValue(100);
	progress->setLabelText(QStringLiteral("\u542f\u52a8\u5b8c\u6210"));
	QApplication::processEvents();

	QTimer::singleShot(450, this, [this, progress, state]() {
		setWindowOpacity(1);
		progress->close();
		progress->deleteLater();
		delete state;
	});
}

mainWidget::mainWidget(QWidget* parent)
	: QMainWindow(parent)
{
	Ui::mainWidgetClass uiSetup;
	uiSetup.setupUi(this);

	m_menuBar = uiSetup.menuBar;
	m_mainToolBar = uiSetup.mainToolBar;

	// 隐藏原来的菜单栏，用自定义TabWidget替代
	m_menuBar->setVisible(false);

	init();
	bindConnect();
}

mainWidget::~mainWidget()
{
	if (m_timer) {
		m_timer->stop();
		delete m_timer;
		m_timer = nullptr;
	}
}

void mainWidget::init()
{
	setWindowIcon(QIcon(":/selectWidget/src/selectWidget/Custom.png"));
	setWindowTitle("TNT基/DNAN基熔铸炸药注装工艺参数匹配设计工具软件");

	// ========== 创建顶部导航TabWidget（替代MenuBar）==========
	m_navTabWidget = new QTabWidget(this);
	m_navTabWidget->setDocumentMode(true);
	m_navTabWidget->setTabPosition(QTabWidget::North);
	// 关键：去掉边框和pane背景，让它看起来像菜单栏
	

	// ========== 导航TabWidget样式表修改 ==========
	m_navTabWidget->setStyleSheet(R"(
    /* --- 核心修复区域 --- */
    QTabWidget::pane {
        border: none;           /* 关键：移除默认的边框 */
        top: -1px;              /* 关键：向上偏移 1px，覆盖掉 TabBar 底部的空隙 */
        background-color: transparent; /* 保持背景透明或设为白色 */
        margin: 0px;            /* 确保没有外边距 */
        padding: 0px;           /* 确保没有内边距 */
    }

    QTabBar {
        -qproperty-expanding: false;
        -qproperty-alignment: AlignLeft;
    }

    QTabBar::tab {
        background-color: #E4E7E9;
        border: none;
        padding: 8px 16px;
        margin-right: 2px;
        /* 这里的 border-bottom 是选中时的下划线，不要在这里加实线边框 */
    }

    QTabBar::tab:selected {
        background-color: white;
        color: #1890ff;
        font-weight: bold;
border-bottom: 2px solid white; /* 改成白色，看起来就没有线了 */
    }
)");


	m_navTabWidget->addTab(new QWidget(), QIcon(":/src/database.svg"), "数据管理");
	m_navTabWidget->addTab(new QWidget(), QIcon(":/src/craft.svg"), "基于产线环境注药工艺参数优化设计");
	m_navTabWidget->addTab(new QWidget(), QIcon(":/src/help.svg"), "帮助");
	m_navTabWidget->setFixedHeight(48);
	m_navTabWidget->setIconSize(QSize(32, 32));


	// ========== 全局样式设置 ==========
	this->setStyleSheet(R"(
		/* 工具栏背景白色 */
		QToolBar {
			background-color: #ffffff;
			border: none;
			border-bottom: 1px solid #E4E7E9;
			spacing: 2px;
			padding: 4px;
		}
		QToolBar::separator {
			background-color: #E4E7E9;
			width: 1px;
			margin: 4px 2px;
		}
		/* 工具栏按钮 */
		QToolButton {
			background-color: transparent;
			border: 1px solid transparent;
			border-radius: 3px;
			padding: 4px;
			color: #333333;
		}
		QToolButton:hover {
			background-color: #f5f5f5;
			border: 1px solid #d0d0d0;
		}
		QToolButton:pressed {
			background-color: #e8e8e8;
		}

		/* 状态栏 */
		QStatusBar {
			background-color: #f0f0f0;
			border-top: 1px solid #E4E7E9;
			color: #333333;
			font-size: 12px;
		}
	)");

	// 状态栏
	QStatusBar* statusbar = statusBar();
	m_statusLabel = new QLabel("内存使用：0%，CPU使用：0%");
	statusbar->addPermanentWidget(m_statusLabel);
	refreshMemoryUsage(m_statusLabel);

	// 工具栏设置
	m_mainToolBar->setMovable(false);
	m_mainToolBar->setFloatable(false);

	// 设置工具栏各组件
	setupGeomWidget();
	setupOperationWidget();
	setupViewWidget();

	// ========== 主内容TabWidget ==========
	m_pMainTabWidget = new QTabWidget(this);
	m_importModelWid = new GFImportModelWidget(m_pMainTabWidget);
	m_dataBaseWid = new DatabaseWidget(m_pMainTabWidget);

	m_pMainTabWidget->addTab(m_importModelWid, "importModelWid");
	m_pMainTabWidget->addTab(m_dataBaseWid, "dataBaseWid");
	m_pMainTabWidget->tabBar()->setVisible(false);

	// ========== 总布局 ==========
	// 创建中心widget来容纳导航Tab + 工具栏 + 内容
	auto* centralWidget = new QWidget(this);
	auto* centralLayout = new QVBoxLayout(centralWidget);
	centralLayout->setContentsMargins(0, 0, 0, 0);
	centralLayout->setSpacing(0);

	// 1. 顶部导航Tab
	centralLayout->addWidget(m_navTabWidget);

	// 2. 工具栏（放在导航下方）
	// 注意：QMainWindow的toolBar是独立的，这里需要把它移到布局中
	// 或者保持QMainWindow的toolBar，但设置其位置
	// 方案：移除QMainWindow的toolBar，手动添加到布局
	removeToolBar(m_mainToolBar);
	centralLayout->addWidget(m_mainToolBar);

	// 3. 主内容区
	centralLayout->addWidget(m_pMainTabWidget, 1);

	setCentralWidget(centralWidget);

	m_navTabWidget->setCurrentIndex(1);
	// 主内容显示模型页面（索引0）
	m_pMainTabWidget->setCurrentIndex(0);
	// 工具栏可见
	m_mainToolBar->setVisible(true);


}

// ============================================================
// 工具栏设置函数（setupGeomWidget, setupOperationWidget, setupViewWidget 不变）
// ============================================================
void mainWidget::setupGeomWidget()
{
	m_importBtn = new QPushButton();
	m_saveBtn = new QPushButton();
	m_saveAsBtn = new QPushButton();
	m_exportBtn = new QPushButton();

	m_importBtn->setIcon(QIcon(":/src/Import.svg"));
	m_saveBtn->setIcon(QIcon(":/src/Save_1.svg"));
	m_saveAsBtn->setIcon(QIcon(":/src/Save_as.svg"));
	m_exportBtn->setIcon(QIcon(":/src/Export.svg"));

	const int btnSize = 32;
	QSize iconSize(btnSize, btnSize); 
	m_importBtn->setIconSize(iconSize);
	m_saveBtn->setIconSize(iconSize);
	m_saveAsBtn->setIconSize(iconSize);
	m_exportBtn->setIconSize(iconSize);

	m_importBtn->setFlat(true);
	m_saveBtn->setFlat(true);
	m_saveAsBtn->setFlat(true);
	m_exportBtn->setFlat(true);

	auto importLabel = new QLabel("导入");
	auto saveLabel = new QLabel("保存");
	auto saveAsLabel = new QLabel("另存为...");
	auto exportLabel = new QLabel("导出");

	auto importVBox = new QVBoxLayout();
	importVBox->addWidget(m_importBtn, 0, Qt::AlignHCenter);
	importVBox->addWidget(importLabel, 0, Qt::AlignHCenter);
	importVBox->setSpacing(2);
	importVBox->setContentsMargins(4, 0, 4, 0);

	auto saveAsVBox = new QVBoxLayout();
	saveAsVBox->addWidget(m_saveAsBtn, 0, Qt::AlignHCenter);
	saveAsVBox->addWidget(saveAsLabel, 0, Qt::AlignHCenter);
	saveAsVBox->setSpacing(2);
	saveAsVBox->setContentsMargins(4, 0, 4, 0);

	auto saveVBox = new QVBoxLayout();
	saveVBox->addWidget(m_saveBtn, 0, Qt::AlignHCenter);
	saveVBox->addWidget(saveLabel, 0, Qt::AlignHCenter);
	saveVBox->setSpacing(2);
	saveVBox->setContentsMargins(4, 0, 4, 0);

	auto exportVBox = new QVBoxLayout();
	exportVBox->addWidget(m_exportBtn, 0, Qt::AlignHCenter);
	exportVBox->addWidget(exportLabel, 0, Qt::AlignHCenter);
	exportVBox->setSpacing(2);
	exportVBox->setContentsMargins(4, 0, 4, 0);

	auto hLayout = new QHBoxLayout();
	hLayout->addLayout(importVBox);
	hLayout->addLayout(saveAsVBox);
	hLayout->addLayout(saveVBox);
	hLayout->addLayout(exportVBox);
	hLayout->addStretch();
	hLayout->setSpacing(4);
	hLayout->setContentsMargins(4, 0, 4, 0);

	auto vLayout = new QVBoxLayout();
	vLayout->addLayout(hLayout);
	vLayout->setContentsMargins(0, 0, 0, 0);
	vLayout->setSpacing(2);

	auto geomWidget = new QWidget();
	geomWidget->setFixedWidth(280);
	geomWidget->setLayout(vLayout);

	m_mainToolBar->addWidget(geomWidget);
	m_mainToolBar->addSeparator();
}

void mainWidget::setupOperationWidget()
{
	m_moveBtn = new QPushButton();
	m_rotateBtn = new QPushButton();
	m_zoomBtn = new QPushButton();
	m_fitAllBtn = new QPushButton();
	m_resetBtn = new QPushButton();

	m_moveBtn->setIcon(QIcon(":/src/Move.svg"));
	m_rotateBtn->setIcon(QIcon(":/src/Rotate.svg"));
	m_zoomBtn->setIcon(QIcon(":/src/Zoom.svg"));
	m_fitAllBtn->setIcon(QIcon(":/src/FitAll.svg"));
	m_resetBtn->setIcon(QIcon(":/src/Reset.svg"));

	const int btnSize = 32;
	QSize iconSize(btnSize, btnSize);
	m_moveBtn->setIconSize(iconSize);
	m_rotateBtn->setIconSize(iconSize);
	m_zoomBtn->setIconSize(iconSize);
	m_fitAllBtn->setIconSize(iconSize);
	m_resetBtn->setIconSize(iconSize);

	m_moveBtn->setFlat(true);
	m_rotateBtn->setFlat(true);
	m_zoomBtn->setFlat(true);
	m_fitAllBtn->setFlat(true);
	m_resetBtn->setFlat(true);

	auto moveLabel = new QLabel("移动");
	auto rotateLabel = new QLabel("旋转");
	auto zoomLabel = new QLabel("缩放");
	auto fitAllLabel = new QLabel("聚焦");
	auto resetLabel = new QLabel("重置");

	auto moveVBox = new QVBoxLayout();
	moveVBox->addWidget(m_moveBtn, 0, Qt::AlignHCenter);
	moveVBox->addWidget(moveLabel, 0, Qt::AlignHCenter);
	moveVBox->setSpacing(2);
	moveVBox->setContentsMargins(4, 2, 4, 2);

	auto rotateVBox = new QVBoxLayout();
	rotateVBox->addWidget(m_rotateBtn, 0, Qt::AlignHCenter);
	rotateVBox->addWidget(rotateLabel, 0, Qt::AlignHCenter);
	rotateVBox->setSpacing(2);
	rotateVBox->setContentsMargins(4, 2, 4, 2);

	auto zoomVBox = new QVBoxLayout();
	zoomVBox->addWidget(m_zoomBtn, 0, Qt::AlignHCenter);
	zoomVBox->addWidget(zoomLabel, 0, Qt::AlignHCenter);
	zoomVBox->setSpacing(2);
	zoomVBox->setContentsMargins(4, 2, 4, 2);

	auto fitAllVBox = new QVBoxLayout();
	fitAllVBox->addWidget(m_fitAllBtn, 0, Qt::AlignHCenter);
	fitAllVBox->addWidget(fitAllLabel, 0, Qt::AlignHCenter);
	fitAllVBox->setSpacing(2);
	fitAllVBox->setContentsMargins(4, 2, 4, 2);

	auto resetVBox = new QVBoxLayout();
	resetVBox->addWidget(m_resetBtn, 0, Qt::AlignHCenter);
	resetVBox->addWidget(resetLabel, 0, Qt::AlignHCenter);
	resetVBox->setSpacing(2);
	resetVBox->setContentsMargins(4, 2, 4, 2);

	auto hLayout = new QHBoxLayout();
	hLayout->addLayout(moveVBox);
	hLayout->addLayout(rotateVBox);
	hLayout->addLayout(zoomVBox);
	hLayout->addLayout(fitAllVBox);
	hLayout->addLayout(resetVBox);
	hLayout->addStretch();
	hLayout->setSpacing(4);
	hLayout->setContentsMargins(4, 2, 4, 2);

	auto vLayout = new QVBoxLayout();
	vLayout->addLayout(hLayout);
	vLayout->setContentsMargins(0, 0, 0, 0);
	vLayout->setSpacing(2);

	auto operationWidget = new QWidget();
	operationWidget->setFixedWidth(260);
	operationWidget->setLayout(vLayout);

	m_mainToolBar->addWidget(operationWidget);
	m_mainToolBar->addSeparator();
}

void mainWidget::setupViewWidget()
{
	m_xBtn = new QPushButton();
	m_yBtn = new QPushButton();
	m_zBtn = new QPushButton();
	m_xNegBtn = new QPushButton();
	m_yNegBtn = new QPushButton();
	m_zNegBtn = new QPushButton();

	const int btnSize = 32;
	QSize iconSize(btnSize, btnSize);
	m_xBtn->setIconSize(iconSize);
	m_yBtn->setIconSize(iconSize);
	m_zBtn->setIconSize(iconSize);
	m_xNegBtn->setIconSize(iconSize);
	m_yNegBtn->setIconSize(iconSize);
	m_zNegBtn->setIconSize(iconSize);

	m_xBtn->setFlat(true);
	m_yBtn->setFlat(true);
	m_zBtn->setFlat(true);
	m_xNegBtn->setFlat(true);
	m_yNegBtn->setFlat(true);
	m_zNegBtn->setFlat(true);

	m_xBtn->setIcon(QIcon(":/src/View all From +X.png"));
	m_yBtn->setIcon(QIcon(":/src/View all From +Y.png"));
	m_zBtn->setIcon(QIcon(":/src/View all From +Z.png"));
	m_xNegBtn->setIcon(QIcon(":/src/View all From -X.png"));
	m_yNegBtn->setIcon(QIcon(":/src/View all From -Y.png"));
	m_zNegBtn->setIcon(QIcon(":/src/View all From -Z.png"));

	auto xLabel = new QLabel("+X");
	auto yLabel = new QLabel("+Y");
	auto zLabel = new QLabel("+Z");
	auto xNegLabel = new QLabel("-X");
	auto yNegLabel = new QLabel("-Y");
	auto zNegLabel = new QLabel("-Z");

	auto xVBox = new QVBoxLayout();
	xVBox->addWidget(m_xBtn, 0, Qt::AlignHCenter);
	xVBox->addWidget(xLabel, 0, Qt::AlignHCenter);
	xVBox->setSpacing(2);
	xVBox->setContentsMargins(4, 2, 4, 2);

	auto yVBox = new QVBoxLayout();
	yVBox->addWidget(m_yBtn, 0, Qt::AlignHCenter);
	yVBox->addWidget(yLabel, 0, Qt::AlignHCenter);
	yVBox->setSpacing(2);
	yVBox->setContentsMargins(4, 2, 4, 2);

	auto zVBox = new QVBoxLayout();
	zVBox->addWidget(m_zBtn, 0, Qt::AlignHCenter);
	zVBox->addWidget(zLabel, 0, Qt::AlignHCenter);
	zVBox->setSpacing(2);
	zVBox->setContentsMargins(4, 2, 4, 2);

	auto xNegVBox = new QVBoxLayout();
	xNegVBox->addWidget(m_xNegBtn, 0, Qt::AlignHCenter);
	xNegVBox->addWidget(xNegLabel, 0, Qt::AlignHCenter);
	xNegVBox->setSpacing(2);
	xNegVBox->setContentsMargins(4, 2, 4, 2);

	auto yNegVBox = new QVBoxLayout();
	yNegVBox->addWidget(m_yNegBtn, 0, Qt::AlignHCenter);
	yNegVBox->addWidget(yNegLabel, 0, Qt::AlignHCenter);
	yNegVBox->setSpacing(2);
	yNegVBox->setContentsMargins(4, 2, 4, 2);

	auto zNegVBox = new QVBoxLayout();
	zNegVBox->addWidget(m_zNegBtn, 0, Qt::AlignHCenter);
	zNegVBox->addWidget(zNegLabel, 0, Qt::AlignHCenter);
	zNegVBox->setSpacing(2);
	zNegVBox->setContentsMargins(4, 2, 4, 2);

	auto hLayout1 = new QHBoxLayout();
	hLayout1->addLayout(xVBox);
	hLayout1->addLayout(yVBox);
	hLayout1->addLayout(zVBox);
	hLayout1->addLayout(xNegVBox);
	hLayout1->addLayout(yNegVBox);
	hLayout1->addLayout(zNegVBox);
	hLayout1->addStretch();
	hLayout1->setSpacing(4);
	hLayout1->setContentsMargins(4, 2, 4, 2);

	auto vLayout = new QVBoxLayout();
	vLayout->addLayout(hLayout1);
	vLayout->setContentsMargins(0, 0, 0, 0);
	vLayout->setSpacing(2);

	auto viewWidget = new QWidget();
	viewWidget->setFixedWidth(280);
	viewWidget->setLayout(vLayout);

	m_mainToolBar->addWidget(viewWidget);
	m_mainToolBar->addSeparator();
}

void mainWidget::setViewDirection(ViewDirection dir)
{
	if (!m_importModelWid)
		return;

	auto occView = m_importModelWid->GetOccView();
	if (!occView)
		return;

	auto state = occView->GetCameraRotationState();
	if (!state)
		return;

	Handle(V3d_View) view = occView->getView();
	if (view.IsNull())
		return;

	switch (dir)
	{
	case View_Xpos: view->SetProj(V3d_Xpos); break;
	case View_Ypos: view->SetProj(V3d_Ypos); break;
	case View_Zpos: view->SetProj(V3d_Zpos); break;
	case View_Xneg: view->SetProj(V3d_Xneg); break;
	case View_Yneg: view->SetProj(V3d_Yneg); break;
	case View_Zneg: view->SetProj(V3d_Zneg); break;
	}
	occView->fitAll();
}

void mainWidget::bindConnect()
{
	// 导航Tab切换
	// 记录上一个有效的页面索引（排除帮助页）

	connect(m_navTabWidget, &QTabWidget::currentChanged, [this](int index) {
		if (index == 0) {
			// 数据库
			m_pMainTabWidget->setCurrentIndex(1);
			m_mainToolBar->setVisible(false);
			m_prevValidIndex = 0;

			// 非admin用户隐藏用户数据库
			if (!m_dataBaseWid) return;
			QTreeWidget* treeWidget = m_dataBaseWid->getQTreeWid();
			if (!treeWidget) return;
			auto ins = ModelDataManager::GetInstance();
			if (!ins) return;
			UserInfo info = ins->GetUserInfo();
			if (info.username != "admin") {
				int size = treeWidget->topLevelItemCount();
				for (int i = 0; i < size; ++i) {
					QTreeWidgetItem* child = treeWidget->topLevelItem(i);
					if (child && child->text(0).contains("用户数据库")) {
						child->setHidden(true);
					}
				}
			}
		}
		else if (index == 1) {
			// 预置装注药模型
			m_pMainTabWidget->setCurrentIndex(0);
			m_mainToolBar->setVisible(true);
			m_prevValidIndex = 1;
		}
		else if (index == 2) {
			// 帮助 - 只弹出对话框，不改变当前界面
			QString aboutText = 
				"软件名称：TNT基/DNAN基熔铸炸药注装工艺参数匹配设计工具软件\n"
				"软件版本：V1.0.0\n"
				"版权所有：南京理工大学\n"
				"开发团队：南京理工大学\n"
				"联系邮箱：wuxingliang94@njust.edu.cn\n"
				"官方网站：https://www.njust.edu.cn\n"
				"版权声明：\n"
				"    本软件受版权保护，未经明确授权不得以任何形式复制、分发、修改或用于商业目的。\n"
				"    如有任何问题，请联系我们。"
			;
			QMessageBox::about(this,
				"TNT基/DNAN基熔铸炸药注装工艺参数匹配设计工具软件",
				aboutText);

			// 帮助弹窗后，切回之前有效的页面，不改变主内容
			m_navTabWidget->setCurrentIndex(m_prevValidIndex);
		}
		});

	connect(m_importBtn, &QPushButton::clicked, [this]() {
		if (m_pMainTabWidget->currentIndex() == 0)
		{
			handleModelImport();
		}
		else if (m_pMainTabWidget->currentIndex() == 1)
		{
			handleExcelImport();
		}
		});

	if (m_importModelWid)
	{
		auto occView = m_importModelWid->GetOccView();
		if (occView) {
			connect(m_moveBtn, &QPushButton::clicked, occView, &OccView::pan);
			connect(m_rotateBtn, &QPushButton::clicked, occView, &OccView::rotate);
			connect(m_zoomBtn, &QPushButton::clicked, occView, &OccView::zoom);
			connect(m_fitAllBtn, &QPushButton::clicked, occView, &OccView::fitAll);
			connect(m_resetBtn, &QPushButton::clicked, occView, &OccView::reset);
		}
	}

	connect(m_xBtn, &QPushButton::clicked, [this]() { setViewDirection(View_Xpos); });
	connect(m_yBtn, &QPushButton::clicked, [this]() { setViewDirection(View_Ypos); });
	connect(m_zBtn, &QPushButton::clicked, [this]() { setViewDirection(View_Zpos); });
	connect(m_xNegBtn, &QPushButton::clicked, [this]() { setViewDirection(View_Xneg); });
	connect(m_yNegBtn, &QPushButton::clicked, [this]() { setViewDirection(View_Yneg); });
	connect(m_zNegBtn, &QPushButton::clicked, [this]() { setViewDirection(View_Zneg); });
}

// ============================================================
// 处理模型导入
// ============================================================
void mainWidget::handleModelImport()
{
	if (!m_importModelWid)
	{
		return;
	}

	QDir privateDir("src/model");
	QString filePath = QFileDialog::getOpenFileName(this, "Open File", privateDir.path(),
		"STEP Files (*.stp *.step);;IGES Files (*.iges *.igs);;VTK Files (*.vtk);;X_T Files (*.x_t);;All Files (*.*)");

	if (filePath.isEmpty())
	{
		return;
	}

	QFileInfo fileInfo(filePath);
	QString model = fileInfo.baseName();
	if (model != "HQ-9B" && model != "YJ-20" && model != "YJ-91A" && model != "CJ-20A")
	{
		QMessageBox::warning(this, "导入失败", "导入文件错误！");
		return;
	}

	auto* tableWid = m_importModelWid->GetGeomPropertyWidget()->GetQTableWidget();
	QTableWidgetItem* modelValueItem = new QTableWidgetItem(model);
	modelValueItem->setTextAlignment(Qt::AlignCenter); // 文本居中
	modelValueItem->setFlags(modelValueItem->flags() & ~Qt::ItemIsEditable); // 不可编辑
	modelValueItem->setBackground(QBrush(QColor(230, 230, 230)));
	tableWid->setItem(1, 2, modelValueItem);

	auto logWidget = m_importModelWid->GetLogWidget();
	logWidget->PrintInfo("开始进行模型建立", true);

	// 关键：强制刷新UI，确保日志立即显示
	QApplication::processEvents();

	// 创建进度对话框
	ProgressDialog* progressDialog = new ProgressDialog("模型建立", m_importModelWid);
	progressDialog->show();

	// 创建工作线程和工作对象
	GeometryImportWorker* worker = new GeometryImportWorker(filePath);
	QThread* workerThread = new QThread();
	worker->moveToThread(workerThread);

	// 连接信号槽
	connect(workerThread, &QThread::started, worker, &GeometryImportWorker::DoWork);
	connect(worker, &GeometryImportWorker::ProgressUpdated,
		progressDialog, &ProgressDialog::SetProgress);
	connect(worker, &GeometryImportWorker::StatusUpdated,
		progressDialog, &ProgressDialog::SetStatusText);
	connect(progressDialog, &ProgressDialog::Canceled,
		worker, &GeometryImportWorker::RequestInterruption,
		Qt::DirectConnection);

	// 处理导入结果
	connect(worker, &GeometryImportWorker::WorkFinished, this,
		[=](bool success, const QString& msg, ModelGeometryInfo info) {
			// 更新日志
			logWidget->PrintInfo(msg, success);

			if (success && !info.shape.IsNull())
			{
				double minX = DBL_MAX;
				double minY = DBL_MAX;
				double maxY = -DBL_MAX; // 新增：用于记录最大Y值，辅助判断底部边
				double maxX = -DBL_MAX;
				gp_Pnt bottomP1, bottomP2; // 修改：记录底部边线的两个端点
				bool hasBottomEdge = false; // 修改：标记是否找到底部边

				TopExp_Explorer exp(info.shape, TopAbs_EDGE);
				for (; exp.More(); exp.Next())
				{
					TopoDS_Edge edge = TopoDS::Edge(exp.Current());
					TopoDS_Vertex v1, v2;
					TopExp::Vertices(edge, v1, v2);
					gp_Pnt p1 = BRep_Tool::Pnt(v1);
					gp_Pnt p2 = BRep_Tool::Pnt(v2);

					bool vertical = (fabs(p1.X() - p2.X()) < 1e-3);
					bool horizontal = (fabs(p1.Y() - p2.Y()) < 1e-3);

					// 寻找最下侧的水平边（作为对称轴）
					if (horizontal) {
						double currentY = p1.Y();
						if (currentY < minY) {
							minY = currentY;
							bottomP1 = p1; bottomP2 = p2; // 记录底部边的两个端点
							hasBottomEdge = true;
						}
					}
					// 顺便记录最大Y值，方便后续逻辑使用
					maxY = std::max(maxY, std::max(p1.Y(), p2.Y()));

					// 寻找最左侧的垂直边（如果后续还需要用到）
					if (vertical) {
						minX = std::min(minX, p1.X());
					}
					maxX = std::max(maxX, std::max(p1.X(), p2.X()));
				}

				// 沿底部水平边对称生成完整模型
				if (hasBottomEdge)
				{
					// 构建对称轴（底部水平边）
					gp_Ax1 mirrorAxis(bottomP1, gp_Dir(bottomP2.XYZ() - bottomP1.XYZ()));

					// 设置镜像变换
					gp_Trsf mirrorTrsf;
					mirrorTrsf.SetMirror(mirrorAxis);

					// 执行镜像
					BRepBuilderAPI_Transform mirrorBRep(info.shape, mirrorTrsf, false);
					TopoDS_Shape mirroredShape = mirrorBRep.Shape();

					// 将原模型与镜像模型进行布尔并集（Fuse）融合
					BRepAlgoAPI_Fuse fuseOp(info.shape, mirroredShape);
					if (fuseOp.IsDone())
					{
						info.symmetricalShape = fuseOp.Shape();
					}
				}

				info.model = model;
				// 保存模型信息
				ModelDataManager::GetInstance()->SetModelGeometryInfo(info);

				// 更新显示
				auto occView = m_importModelWid->GetOccView();
				Handle(AIS_InteractiveContext) context = occView->getContext();
				context->EraseAll(true);

				Handle(AIS_Shape) modelPresentation = new AIS_Shape(info.shape);
				context->SetDisplayMode(modelPresentation, AIS_Shaded, true);
				context->SetColor(modelPresentation, Quantity_Color(0.0, 1.0, 1.0, Quantity_TOC_RGB), true);
				context->Display(modelPresentation, false);
				m_importModelWid->RedisplayOven();
				occView->fitAll();

				// 更新属性窗口
				auto geomProWid = m_importModelWid->findChild<GeomPropertyWidget*>();
				geomProWid->UpdataPropertyInfo();

				// 默认数据库数据
				auto shellPropertyWidget = m_importModelWid->GetShellPropertyWidget();
				auto propellantPropertyWidget = m_importModelWid->GetPropellantPropertyWidget();
				auto gelatinPropertyWidget = m_importModelWid->GetGelatinPropertyWidget();
				shellPropertyWidget->setMasterialData(model);
				propellantPropertyWidget->setMasterialData(model);
				gelatinPropertyWidget->setMasterialData(model);
			}
			else if (!success)
			{
				QMessageBox::warning(this, "导入失败", msg);
			}

			// 清理资源
			progressDialog->close();
			workerThread->quit();
			if (!workerThread->wait(500))
			{
				workerThread->terminate();
			}
			worker->deleteLater();
			workerThread->deleteLater();
			progressDialog->deleteLater();

			// 截图计算模型
			QString m_privateDirPath = "src/template/main.png";
			QDir privateDir(m_privateDirPath);
			auto treeModelWidget=m_importModelWid->GetGFTreeModelWidget();
			auto wordExporter=treeModelWidget->GetWordExporter();
			wordExporter->captureWidgetToFile(m_importModelWid->GetOccView(), m_privateDirPath);
		});

	// 启动线程
	workerThread->start();
}

// ============================================================
// 加载STEP文件
// ============================================================
bool mainWidget::loadStepFile(const QString& filePath, TopoDS_Shape& outShape, ModelGeometryInfo& outInfo)
{
	STEPControl_Reader reader;
	/*if (reader.ReadFile(filePath.toStdString().c_str()) != IFSelect_RetDone) {
		return false;
	}

	reader.PrintCheckLoad(Standard_False, IFSelect_ItemsByEntity);
	Standard_Integer nbRoots = reader.NbRootsForTransfer();
	if (nbRoots <= 0) 
		return false;

	reader.TransferRoots();
	outShape = reader.OneShape();

	if (outShape.IsNull()) 
		return false;*/

	return computeBBox(outShape, filePath, outInfo);

}

// ============================================================
// 加载STL文件
// ============================================================
bool mainWidget::loadStlFile(const QString& filePath, TopoDS_Shape& outShape, ModelGeometryInfo& outInfo)
{
	StlAPI_Reader reader;
	if (!reader.Read(outShape, filePath.toStdString().c_str())) {
		return false;
	}

	if (outShape.IsNull()) return false;

	return computeBBox(outShape, filePath, outInfo);
}

// ============================================================
// 计算边界框（消除重复代码）
// ============================================================
bool mainWidget::computeBBox(const TopoDS_Shape& shape, const QString& filePath, ModelGeometryInfo& outInfo)
{
	Bnd_Box bbox;
	BRepBndLib::Add(shape, bbox);
	bbox.SetGap(0.0);

	Standard_Real xmin, ymin, zmin, xmax, ymax, zmax;
	bbox.Get(xmin, ymin, zmin, xmax, ymax, zmax);

	outInfo.shape = shape;
	outInfo.path = filePath;
	outInfo.theXmin = xmin;
	outInfo.theYmin = ymin;
	outInfo.theZmin = zmin;
	outInfo.theXmax = xmax;
	outInfo.theYmax = ymax;
	outInfo.theZmax = zmax;
	outInfo.length = static_cast<double>(xmax - xmin);
	outInfo.width = static_cast<double>(ymax - ymin);
	outInfo.height = static_cast<double>(zmax - zmin);

	return true;
}

// ============================================================
// 处理Excel导入
// ============================================================
void mainWidget::handleExcelImport()
{
	QString filter = "Excel files (*.xlsx *.xls)";
	QString filePath = QFileDialog::getOpenFileName(this,
		"打开Excel",
		QDir::currentPath(), filter);

	if (filePath.isEmpty()) return;

	// TODO: 实现Excel导入逻辑
	qDebug() << "Excel file selected:" << filePath;
}

// ============================================================
// 内存和CPU监控
// ============================================================
void mainWidget::refreshMemoryUsage(QLabel* statusLabel)
{
	// 安全地重置定时器
	if (m_timer) {
		m_timer->stop();
		disconnect(m_timer, nullptr, nullptr, nullptr);
		delete m_timer;
	}

	m_timer = new QTimer(this);
	m_timer->setInterval(5000); // 5秒刷新
	connect(m_timer, &QTimer::timeout, [this, statusLabel]() {
		getMemoryUsage(statusLabel);
		});

	GetSystemTimes(&m_prevIdleTime, &m_prevKernelTime, &m_prevUserTime);
	m_isFirstSample = true;
	m_timer->start();
	getMemoryUsage(statusLabel);
}

void mainWidget::getMemoryUsage(QLabel* statusLabel)
{
	QString memoryText = "0.00";
	QString cpuText = "0.00";

	// 内存使用率
	MEMORYSTATUSEX statex;
	statex.dwLength = sizeof(statex);
	if (GlobalMemoryStatusEx(&statex)) {
		ULONGLONG totalPhys = statex.ullTotalPhys;
		ULONGLONG availPhys = statex.ullAvailPhys;
		if (totalPhys > 0) {
			double memoryUsage = ((totalPhys - availPhys) / static_cast<double>(totalPhys)) * 100.0;
			memoryText = QString::number(memoryUsage, 'f', 2);
		}
	}
	else {
		qWarning() << "Failed to get memory info, error:" << GetLastError();
		memoryText = "获取失败";
	}

	// CPU使用率
	FILETIME currIdleTime, currKernelTime, currUserTime;
	if (!GetSystemTimes(&currIdleTime, &currKernelTime, &currUserTime)) {
		qWarning() << "Failed to get system times, error:" << GetLastError();
		cpuText = "获取失败";
	}
	else {
		if (m_isFirstSample) {
			m_prevIdleTime = currIdleTime;
			m_prevKernelTime = currKernelTime;
			m_prevUserTime = currUserTime;
			m_isFirstSample = false;
			cpuText = "0.00";
		}
		else {
			ULONGLONG idleDiff = fileTimeToULL(currIdleTime) - fileTimeToULL(m_prevIdleTime);
			ULONGLONG kernelDiff = fileTimeToULL(currKernelTime) - fileTimeToULL(m_prevKernelTime);
			ULONGLONG userDiff = fileTimeToULL(currUserTime) - fileTimeToULL(m_prevUserTime);

			ULONGLONG totalSysDiff = kernelDiff + userDiff;

			if (totalSysDiff == 0) {
				cpuText = "0.00";
			}
			else {
				double cpuUsage = (1.0 - static_cast<double>(idleDiff) / totalSysDiff) * 100.0;
				cpuUsage = qBound(0.0, cpuUsage, 100.0);
				cpuText = QString::number(cpuUsage, 'f', 2);
			}

			m_prevIdleTime = currIdleTime;
			m_prevKernelTime = currKernelTime;
			m_prevUserTime = currUserTime;
		}
	}

	statusLabel->setText(QString("内存使用：%1%，CPU使用：%2%")
		.arg(memoryText).arg(cpuText));
}

ULONGLONG mainWidget::fileTimeToULL(const FILETIME& ft)
{
	ULARGE_INTEGER ul;
	ul.LowPart = ft.dwLowDateTime;
	ul.HighPart = ft.dwHighDateTime;
	return ul.QuadPart;
}

void mainWidget::showEvent(QShowEvent* event)
{
	QMainWindow::showEvent(event);

	if (m_ovenLoaded)
		return;
	m_ovenLoaded = true;

	// Delay until OccView finished first layout
	QTimer::singleShot(0, this, &mainWidget::loadOvenModel);
}

void mainWidget::loadOvenModel()
{
	if (!m_importModelWid)
		return;
	m_importModelWid->LoadOvenModel();
}