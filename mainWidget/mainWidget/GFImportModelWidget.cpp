#include "GFImportModelWidget.h"

#include <AIS_Shape.hxx>
#include <AIS_ColorScale.hxx>
#include <STEPControl_Reader.hxx>
#include <Prs3d_LineAspect.hxx>
#include <BinTools.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRepTools.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Edge.hxx>
#include <StlAPI_Reader.hxx>
#include <RWStl.hxx>
#include <Quantity_ColorRGBA.hxx>
#include <Graphic3d_NameOfMaterial.hxx>
#include <Quantity_NameOfColor.hxx>
#include <MeshVS_Mesh.hxx>
#include <MeshVS_Drawer.hxx>
#include <MeshVS_DrawerAttribute.hxx>
#include <MeshVS_MeshPrsBuilder.hxx>
#include <MeshVS_NodalColorPrsBuilder.hxx>

#include <QSplitter>
#include <QHBoxLayout>
#include <QLabel>
#include <QTabWidget>
#include <QGridLayout>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QTimer>

#include <V3d_View.hxx>
#include <V3d_TypeOfOrientation.hxx>

#include "OccView.h"
#include "GFLogWidget.h"
#include "GFTreeModelWidget.h"
#include "colour_change_algrithm.h"
#include "APISetNodeValue.h"
#include "BaseCurvePlotWidget.h"
#include "ModelDataManager.h"

GFImportModelWidget::GFImportModelWidget(QWidget* parent)
	: QWidget(parent)
{
	initPropertyWidgets();
	initLayout();
	initConnections();
	setupPropertyMapping();
}

GFImportModelWidget::~GFImportModelWidget()
{
}

// ============================================================
// 初始化属性控件
// ============================================================
void GFImportModelWidget::initPropertyWidgets()
{
	m_treeModelWidget = new GFTreeModelWidget(this);
	m_PropertyStackWidget = new QStackedWidget(this);

	// 初始化所有 PropertyWidget
	m_geomPropertyWidget = new GeomPropertyWidget(this);
	m_materialPropertyWidget = new MaterialPropertyWidget(this);
	m_meshPropertyWidget = new MeshPropertyWidget(this);
	m_shellPropertyWidget = new ShellPropertyWidget(this);
	m_propellantPropertyWidget = new PropellantPropertyWidget(this);
	m_projectPropertyWidge = new ProjectPropertyWidge(this);
	m_calculationPropertyWidget = new CalculationPropertyWidget(this);
	m_gelatinPropertyWidget = new GelatinPropertyWidget(this);
	m_preForwardDesignPropertyWidget = new PreForwardDesignPropertyWidget(this);
	m_preReverseOptimizationPropertyWidget = new PreReverseOptimizationPropertyWidget(this);
	m_inForwardDesignPropertyWidget = new InForwardDesignPropertyWidget(this);
	m_inReverseOptimizationPropertyWidget = new InReverseOptimizationPropertyWidget(this);
	m_databasePropertyWidget = new DatabasePropertyWidget(this);

	// 添加到 QStackedWidget
	m_PropertyStackWidget->addWidget(m_geomPropertyWidget);
	m_PropertyStackWidget->addWidget(m_materialPropertyWidget);
	m_PropertyStackWidget->addWidget(m_meshPropertyWidget);
	m_PropertyStackWidget->addWidget(m_shellPropertyWidget);
	m_PropertyStackWidget->addWidget(m_propellantPropertyWidget);
	m_PropertyStackWidget->addWidget(m_projectPropertyWidge);
	m_PropertyStackWidget->addWidget(m_calculationPropertyWidget);
	m_PropertyStackWidget->addWidget(m_gelatinPropertyWidget);
	m_PropertyStackWidget->addWidget(m_preForwardDesignPropertyWidget);
	m_PropertyStackWidget->addWidget(m_preReverseOptimizationPropertyWidget);
	m_PropertyStackWidget->addWidget(m_inForwardDesignPropertyWidget);
	m_PropertyStackWidget->addWidget(m_inReverseOptimizationPropertyWidget);
	m_PropertyStackWidget->addWidget(m_databasePropertyWidget);
}

// ============================================================
// 设置属性页映射表
// ============================================================
void GFImportModelWidget::setupPropertyMapping()
{
	m_propertyMap.insert("Geometry", m_geomPropertyWidget);
	m_propertyMap.insert("PhysicalProperty", m_materialPropertyWidget);
	m_propertyMap.insert("Steel", m_shellPropertyWidget);
	m_propertyMap.insert("Propellant", m_propellantPropertyWidget);
	m_propertyMap.insert("ComputationalModel", m_calculationPropertyWidget);
	m_propertyMap.insert("Project", m_projectPropertyWidge);
	m_propertyMap.insert("Gelatin", m_gelatinPropertyWidget);
	m_propertyMap.insert("DataBase", m_databasePropertyWidget);
	m_propertyMap.insert("Calculation", m_calculationPropertyWidget);
	m_propertyMap.insert("Mesh", m_meshPropertyWidget);
	m_propertyMap.insert("PreForwardDesign", m_preForwardDesignPropertyWidget);
	m_propertyMap.insert("PreReverseOptimization", m_preReverseOptimizationPropertyWidget);
	m_propertyMap.insert("InForwardDesign", m_inForwardDesignPropertyWidget);
	m_propertyMap.insert("InReverseOptimization", m_inReverseOptimizationPropertyWidget);
}

// ============================================================
// 根据 itemData 获取对应的属性页
// ============================================================
QWidget* GFImportModelWidget::getPropertyWidget(const QString& itemData)
{
	return m_propertyMap.value(itemData, nullptr);
}

// ============================================================
// 初始化布局
// ============================================================
void GFImportModelWidget::initLayout()
{
	// ========== 左侧分割器（树 + 属性表） ==========
	auto leftSplitter = new QSplitter(Qt::Vertical, this);
	leftSplitter->setMinimumWidth(360);
	leftSplitter->setHandleWidth(2);
	leftSplitter->setContentsMargins(0, 0, 0, 0);
	leftSplitter->setStyleSheet("QSplitter::handle { background: #cccccc; }");
	leftSplitter->addWidget(m_treeModelWidget);
	leftSplitter->addWidget(m_PropertyStackWidget);
	leftSplitter->setStretchFactor(0, 2);
	leftSplitter->setStretchFactor(1, 1);

	// ========== TabWidget ==========
	m_pMainTabWidget = new QTabWidget();
	m_pMainTabWidget->setDocumentMode(true);
	m_pMainTabWidget->setStyleSheet(R"(
    QTabWidget::pane {
        border: 1px solid #cccccc;
        background-color: #ffffff;
        top: -1px;
    }
    QTabBar::tab {
        background-color: #87CEEB;        /* 浅蓝色 */
        border: 1px solid #5DADE2;
        border-bottom: none;
        border-top-left-radius: 4px;
        border-top-right-radius: 4px;
        padding: 6px 16px;
        margin-right: 2px;
        font-size: 12px;
        font-family: "Microsoft YaHei";
        color: #ffffff;                  /* 白色字体 */
    }
    QTabBar::tab:selected {
        background-color: #1E90FF;       /* 深蓝色 */
        color: #ffffff;
        border-bottom: 2px solid #0066cc;
    }
    QTabBar::tab:hover:!selected {
        background-color: #5DADE2;       /* 中蓝色 */
    }
)");

	// ----- 主场景 -----
	auto mainSceneWidget = new QWidget();
	auto hLayout = new QHBoxLayout(mainSceneWidget);
	hLayout->setContentsMargins(0, 0, 0, 0);
	hLayout->setSpacing(4);

	// ---------- 左侧：OccView + 底部工具 ----------
	auto leftWidget = new QWidget();
	auto vLayout = new QVBoxLayout(leftWidget);
	vLayout->setContentsMargins(0, 0, 0, 0);
	vLayout->setSpacing(2);

	m_OccView = new OccView(this);
	m_OccView->setMinimumSize(320, 320);
	m_OccView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

	m_ToolsAnimationWidget = new ToolsAnimationWidget(this);
	m_ToolsAnimationWidget->setMaximumHeight(100);

	vLayout->addWidget(m_OccView, 1);
	vLayout->addWidget(m_ToolsAnimationWidget);

	// ---------- 右侧：可切换的 QStackedWidget ----------
	m_pRightStackedWidget = new QStackedWidget(this);
	m_pRightStackedWidget->setFixedWidth(280);

	m_PreForwardTimeTempWid = new PreForwardTimeTempWid(this);
	m_InForwardMassTimeWid = new InForwardMassTimeWid(this);

	m_pRightStackedWidget->addWidget(m_PreForwardTimeTempWid);  // index 0
	m_pRightStackedWidget->addWidget(m_InForwardMassTimeWid);   // index 1
	m_pRightStackedWidget->setCurrentIndex(0);

	// ---------- 组装 ----------
	hLayout->addWidget(leftWidget, 1);              // 左侧拉伸
	hLayout->addWidget(m_pRightStackedWidget, 0);  // 右侧固定
	m_pRightStackedWidget->hide();

	m_pMainTabWidget->addTab(mainSceneWidget, QString::fromLocal8Bit("主场景"));

	// ----- 注药工艺（6 图表网格，带滚动） -----
	// 创建滚动区域
	auto* scrollArea = new QScrollArea(this);
	scrollArea->setWidgetResizable(true);
	scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 禁用水平滚动
	scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);     // 按需垂直滚动
	scrollArea->setFrameShape(QFrame::NoFrame);
	scrollArea->setStyleSheet("QScrollArea { background-color: #ffffff; border: none; }");

	// 滚动区域内的widget
	auto* scrollContent = new QWidget();
	auto* inForwardGridLayout = new QGridLayout(scrollContent);
	inForwardGridLayout->setSpacing(2);                    // 减小间距从5到2
	inForwardGridLayout->setContentsMargins(4, 4, 4, 4);   // 减小边距从10,5到4,4


	m_InForwardDensityTempWid = new InForwardDensityTempWid(this);
	m_InForwardDensityValveWid = new InForwardDensityValveWid(this);
	m_InForwardDensityVacuumWid = new InForwardDensityVacuumWid(this);
	m_InForwardTimeTempWid = new InForwardTimeTempWid(this);
	m_InForwardTimeValveWid = new InForwardTimeValveWid(this);
	m_InForwardTimeVacuumWid = new InForwardTimeVacuumWid(this);

	// 左列：密度相关
	inForwardGridLayout->addWidget(m_InForwardDensityTempWid, 0, 0);
	inForwardGridLayout->addWidget(m_InForwardDensityValveWid, 1, 0);
	inForwardGridLayout->addWidget(m_InForwardDensityVacuumWid, 2, 0);

	// 右列：时间相关
	inForwardGridLayout->addWidget(m_InForwardTimeTempWid, 0, 1);
	inForwardGridLayout->addWidget(m_InForwardTimeValveWid, 1, 1);
	inForwardGridLayout->addWidget(m_InForwardTimeVacuumWid, 2, 1);

	// 列等宽
	inForwardGridLayout->setColumnStretch(0, 1);
	inForwardGridLayout->setColumnStretch(1, 1);
	// 行等高（关键！让三行均分垂直空间）
	inForwardGridLayout->setRowStretch(0, 1);
	inForwardGridLayout->setRowStretch(1, 1);
	inForwardGridLayout->setRowStretch(2, 1);

	scrollArea->setWidget(scrollContent);
	m_pMainTabWidget->addTab(scrollArea, QString::fromLocal8Bit("注药工艺"));

	// ========== 日志窗口 ==========
	m_LogWidget = new GFLogWidget(this);
	m_LogWidget->setMinimumHeight(100);
	m_LogWidget->setMaximumHeight(250);

	// 右侧垂直分割器（TabWidget + 日志）
	auto rightSplitter = new QSplitter(Qt::Vertical, this);
	rightSplitter->setHandleWidth(3);
	rightSplitter->setStyleSheet("QSplitter::handle { background: #aaaaaa; }");
	rightSplitter->setContentsMargins(0, 0, 0, 0);
	rightSplitter->addWidget(m_pMainTabWidget);
	rightSplitter->addWidget(m_LogWidget);
	rightSplitter->setStretchFactor(0, 5);
	rightSplitter->setStretchFactor(1, 2);
	rightSplitter->setCollapsible(0, false);
	rightSplitter->setCollapsible(1, false);  // 日志区不允许折叠到 0

	// ========== 主水平分割器（左侧 + 右侧） ==========
	auto mainSplitter = new QSplitter(Qt::Horizontal, this);
	mainSplitter->setHandleWidth(3);
	mainSplitter->setStyleSheet("QSplitter::handle { background: #aaaaaa; }");
	mainSplitter->setContentsMargins(0, 0, 0, 0);
	mainSplitter->addWidget(leftSplitter);
	mainSplitter->addWidget(rightSplitter);
	mainSplitter->setStretchFactor(0, 1);
	mainSplitter->setStretchFactor(1, 3);
	mainSplitter->setCollapsible(0, false);
	mainSplitter->setCollapsible(1, false);

	auto mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(mainSplitter);
	mainLayout->setContentsMargins(0, 0, 0, 0);
	setLayout(mainLayout);
}

// ============================================================
// 初始化信号连接
// ============================================================
void GFImportModelWidget::initConnections()
{
	connect(m_treeModelWidget, &GFTreeModelWidget::itemClicked,
		this, &GFImportModelWidget::onTreeItemClicked);
}

static void ApplyOvenAppearance(const Handle(AIS_Shape)& presentation)
{
	presentation->SetDisplayMode(AIS_Shaded);
	// Brushed aluminium keeps panel shading. The old light color plus 0.75
	// transparency washed the whole chamber out to white.
	presentation->SetMaterial(Graphic3d_NOM_ALUMINIUM);
	presentation->SetColor(Quantity_Color(0.48, 0.50, 0.53, Quantity_TOC_RGB));
	presentation->SetTransparency(0.9);
	Handle(Prs3d_Drawer) drawer = presentation->Attributes();
	// A cached mesh is already fine enough. Re-tessellating here repeats the slow part of startup.
	if (BRepTools::Triangulation(presentation->Shape(), RealLast()))
		drawer->SetAutoTriangulation(Standard_False);
	drawer->SetFaceBoundaryDraw(true);
	drawer->SetFaceBoundaryAspect(new Prs3d_LineAspect(
		Quantity_Color(0.22, 0.24, 0.26, Quantity_TOC_RGB), Aspect_TOL_SOLID, 1.0));
}

static void ShowOven(const Handle(AIS_InteractiveContext)& context, const Handle(AIS_Shape)& presentation, const Standard_Boolean updateViewer)
{
	ApplyOvenAppearance(presentation);
	// Selection mode -1 displays the oven without making it selectable or highlighted.
	context->Display(presentation, AIS_Shaded, -1, updateViewer);
	context->Deactivate(presentation);
}

QString GFImportModelWidget::LocateOvenStepFile()
{
	const QString rel = QStringLiteral("src/Oven.stp");
	const QString appDir = QCoreApplication::applicationDirPath();
	QStringList candidates;
	candidates << QDir::current().filePath(rel);
	candidates << QDir(appDir).filePath(rel);
	candidates << QDir(appDir).filePath(QStringLiteral("../") + rel);
	candidates << QDir(appDir).filePath(QStringLiteral("../../") + rel);
	candidates << QDir(appDir).filePath(QStringLiteral("../../mainWidget/") + rel);
	candidates << QDir(appDir).filePath(QStringLiteral("../mainWidget/") + rel);
	candidates << QDir(appDir).filePath(QStringLiteral("../../mainWidget/mainWidget/") + rel);
	candidates << QDir(appDir).filePath(QStringLiteral("../../../mainWidget/mainWidget/") + rel);

	for (const QString& p : candidates) {
		if (QFileInfo::exists(p))
			return QFileInfo(p).absoluteFilePath();
	}
	return QString();
}

static QString OvenCachePath(const QString& stepPath)
{
	return QFileInfo(stepPath).dir().filePath(QStringLiteral("Oven.brep"));
}

static bool OvenCacheIsFresh(const QString& stepPath, const QString& cachePath)
{
	const QFileInfo stepInfo(stepPath);
	const QFileInfo cacheInfo(cachePath);
	return cacheInfo.exists()
		&& cacheInfo.size() > 1024
		&& cacheInfo.lastModified() >= stepInfo.lastModified();
}

static void EnsureOvenMesh(const TopoDS_Shape& shape)
{
	if (shape.IsNull() || BRepTools::Triangulation(shape, RealLast()))
		return;

	Bnd_Box box;
	BRepBndLib::Add(shape, box, Standard_False);
	if (box.IsVoid())
		return;

	Standard_Real xmin = 0, ymin = 0, zmin = 0, xmax = 0, ymax = 0, zmax = 0;
	box.Get(xmin, ymin, zmin, xmax, ymax, zmax);
	Standard_Real maxComp = xmax - xmin;
	if (ymax - ymin > maxComp)
		maxComp = ymax - ymin;
	if (zmax - zmin > maxComp)
		maxComp = zmax - zmin;

	// Same relative deflection StdPrs uses (0.001 * max dimension * 4), so the saved mesh is reused.
	Standard_Real deflection = maxComp * 0.001 * 4.0;
	if (deflection < 1.0e-7)
		deflection = 1.0e-7;

	BRepMesh_IncrementalMesh mesher(shape, deflection, Standard_False, 0.5, Standard_True);
	(void)mesher;
}

static bool WriteOvenCache(const QString& cachePath, const TopoDS_Shape& shape)
{
	const QString tempPath = cachePath + QStringLiteral(".tmp");
	QFile::remove(tempPath);
	const QByteArray tempUtf8 = tempPath.toUtf8();
	if (!BinTools::Write(shape, tempUtf8.constData())) {
		QFile::remove(tempPath);
		return false;
	}

	QFile::remove(cachePath);
	if (!QFile::rename(tempPath, cachePath)) {
		QFile::remove(tempPath);
		return false;
	}
	return true;
}

bool GFImportModelWidget::ReadOvenShape(const QString& path, TopoDS_Shape& shape, QString& error, std::atomic<int>* phase)
{
	shape.Nullify();
	if (phase)
		phase->store(1);

	const QString cachePath = OvenCachePath(path);
	if (OvenCacheIsFresh(path, cachePath)) {
		if (phase)
			phase->store(2);
		bool cacheOk = false;
		try {
			const QByteArray cacheUtf8 = cachePath.toUtf8();
			cacheOk = BinTools::Read(shape, cacheUtf8.constData()) && !shape.IsNull();
		}
		catch (...) {
			cacheOk = false;
			shape.Nullify();
		}
		if (cacheOk) {
			try {
				if (!BRepTools::Triangulation(shape, RealLast())) {
					EnsureOvenMesh(shape);
					if (BRepTools::Triangulation(shape, RealLast()))
						WriteOvenCache(cachePath, shape);
				}
			}
			catch (...) {
			}
			return true;
		}
		shape.Nullify();
		QFile::remove(cachePath);
	}

	STEPControl_Reader reader;
	const QByteArray utf8Bytes = path.toUtf8();
	if (reader.ReadFile(utf8Bytes.constData()) != IFSelect_RetDone) {
		error = QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25\uff1a\u6a21\u578b\u8bfb\u53d6\u5931\u8d25");
		return false;
	}

	if (phase)
		phase->store(2);
	if (reader.TransferRoots() <= 0) {
		error = QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25\uff1a\u6a21\u578b\u8f6c\u6362\u5931\u8d25");
		return false;
	}

	shape = reader.OneShape();
	if (shape.IsNull()) {
		error = QStringLiteral("\u8f6f\u4ef6\u542f\u52a8\u5931\u8d25\uff1a\u6a21\u578b\u4e3a\u7a7a");
		return false;
	}

	try {
		EnsureOvenMesh(shape);
		WriteOvenCache(cachePath, shape);
	}
	catch (...) {
	}
	return true;
}

void GFImportModelWidget::SetOvenShape(const TopoDS_Shape& shape)
{
	m_ovenShape = shape;
}

void GFImportModelWidget::displayLoadedOven()
{
	Handle(AIS_InteractiveContext) context = m_OccView->getContext();
	if (context.IsNull() || m_ovenShape.IsNull())
		return;

	if (!m_ovenPresentation.IsNull())
		context->Remove(m_ovenPresentation, Standard_False);

	m_ovenPresentation = new AIS_Shape(m_ovenShape);
	ShowOven(context, m_ovenPresentation, Standard_True);
	m_OccView->fitAll();

	if (m_LogWidget)
		m_LogWidget->PrintInfo(QStringLiteral("软件初始化"), true);
}

void GFImportModelWidget::LoadOvenModel()
{
	if (!m_OccView)
		return;

	if (m_OccView->getContext().IsNull())
	{
		QTimer::singleShot(50, this, [this]() { LoadOvenModel(); });
		return;
	}

	if (m_ovenShape.IsNull()) {
		const QString stepPath = LocateOvenStepFile();
		if (stepPath.isEmpty()) {
			if (m_LogWidget)
				m_LogWidget->PrintInfo(QStringLiteral("Oven.stp not found"), false);
			return;
		}

		QString error;
		if (!ReadOvenShape(stepPath, m_ovenShape, error, nullptr)) {
			if (m_LogWidget)
				m_LogWidget->PrintInfo(error, false);
			return;
		}
	}

	displayLoadedOven();
}

void GFImportModelWidget::RedisplayOven()
{
	if (!m_OccView || m_ovenShape.IsNull())
		return;

	Handle(AIS_InteractiveContext) context = m_OccView->getContext();
	if (context.IsNull())
		return;

	if (m_ovenPresentation.IsNull())
		m_ovenPresentation = new AIS_Shape(m_ovenShape);
	ShowOven(context, m_ovenPresentation, Standard_True);
}

void GFImportModelWidget::HideImportedModel()
{
	if (!m_OccView)
		return;

	Handle(AIS_InteractiveContext) context = m_OccView->getContext();
	if (context.IsNull())
		return;

	AIS_ListOfInteractive displayed;
	context->DisplayedObjects(displayed);
	for (AIS_ListIteratorOfListOfInteractive it(displayed); it.More(); it.Next())
	{
		Handle(AIS_Shape) shape = Handle(AIS_Shape)::DownCast(it.Value());
		if (shape.IsNull() || shape == m_ovenPresentation)
			continue;
		context->Erase(shape, Standard_False);
	}
	context->UpdateCurrentViewer();
}

// ============================================================
// 显示模型形状（提取的公共函数）
// ============================================================
void GFImportModelWidget::displayModelShape(OccView* occView)
{
	if (!occView) return;

	auto modelInfo = ModelDataManager::GetInstance()->GetModelGeometryInfo();
	if (modelInfo.shape.IsNull()) return;

	Handle(AIS_InteractiveContext) context = occView->getContext();
	if (context.IsNull()) return;

	context->EraseAll(true);
	Handle(AIS_Shape) modelPresentation = new AIS_Shape(modelInfo.shape);
	context->SetDisplayMode(modelPresentation, AIS_Shaded, true);
	context->SetColor(modelPresentation, Quantity_Color(0.0, 1.0, 1.0, Quantity_TOC_RGB), true);
	context->Display(modelPresentation, false);
	RedisplayOven();
	occView->fitAll();
}

// ============================================================
// 显示网格
// ============================================================
void GFImportModelWidget::displayMeshEdges(OccView* occView)
{
	if (!occView) return;

	auto meshInfo = ModelDataManager::GetInstance()->GetModelMeshInfo();
	if (!meshInfo.isChecked) return;

	Handle(AIS_InteractiveContext) context = occView->getContext();
	if (context.IsNull()) return;

	BRep_Builder builder;
	TopoDS_Compound compound;
	builder.MakeCompound(compound);

	auto tri = meshInfo.triangleStructure;
	auto myEdges = tri.GetMyEdge();
	auto myNodeCoords = tri.GetmyNodeCoords();

	for (const auto& edge : myEdges)
	{
		Standard_Integer node1ID = edge.first;
		Standard_Integer node2ID = edge.second;

		Standard_Real x1 = myNodeCoords->Value(node1ID, 1);
		Standard_Real y1 = myNodeCoords->Value(node1ID, 2);
		Standard_Real z1 = myNodeCoords->Value(node1ID, 3);

		Standard_Real x2 = myNodeCoords->Value(node2ID, 1);
		Standard_Real y2 = myNodeCoords->Value(node2ID, 2);
		Standard_Real z2 = myNodeCoords->Value(node2ID, 3);

		gp_Pnt p1(x1, y1, z1);
		gp_Pnt p2(x2, y2, z2);

		TopoDS_Vertex v1 = BRepBuilderAPI_MakeVertex(p1);
		TopoDS_Vertex v2 = BRepBuilderAPI_MakeVertex(p2);
		TopoDS_Edge edgeShape = BRepBuilderAPI_MakeEdge(v1, v2);

		builder.Add(compound, edgeShape);
	}

	Handle(AIS_Shape) aisCompound = new AIS_Shape(compound);
	context->EraseAll(true);
	context->Display(aisCompound, Standard_False);
	RedisplayOven();
}

// ============================================================
// 显示正向设计结果
// ============================================================
bool GFImportModelWidget::displayPreForwardDesignResult(OccView* occView)
{
	if (!occView)
	{
		return false;
	}

	auto preForwardInfo = ModelDataManager::GetInstance()->GetPreForwardPropertyInfo();
	if (!preForwardInfo.isChecked)
	{
		return false;
	}

	auto toolsAnimationWidget = GetToolsAnimationWidget();
	if (!toolsAnimationWidget)
	{
		return false;
	}

	Handle(AIS_InteractiveContext) context = occView->getContext();
	if (context.IsNull())
	{
		return false;
	}

	context->EraseAll(true);
	RedisplayOven();

	std::vector<double> nodeValues;
	APISetNodeValue::SetPreForwardDesignResult(occView, nodeValues, toolsAnimationWidget->GetCurrentFrameIndex());

	if (!preForwardInfo.m_ColorScale.IsNull())
	{
		Graphic3d_Vec2i offset(0, Standard_Integer(550));
		context->SetTransformPersistence(preForwardInfo.m_ColorScale,
			new Graphic3d_TransformPers(Graphic3d_TMF_2d, Aspect_TOTP_LEFT_UPPER, offset));
		context->SetDisplayMode(preForwardInfo.m_ColorScale, 1, Standard_False);
		context->Display(preForwardInfo.m_ColorScale, Standard_True);
		return true;
	}
	return false;
}

bool GFImportModelWidget::displayInForwardDesignResult(OccView* occView)
{
	if (!occView)
	{
		return false;
	}

	auto inForwardInfo = ModelDataManager::GetInstance()->GetInForwardPropertyInfo();
	if (!inForwardInfo.isChecked) 
	{
		return false;
	}

	auto toolsAnimationWidget = GetToolsAnimationWidget();
	if (!toolsAnimationWidget) 
	{
		return false;
	}

	Handle(AIS_InteractiveContext) context = occView->getContext();
	if (context.IsNull()) 
	{
		return false;
	}

	context->EraseAll(true);
	RedisplayOven();

	std::vector<double> nodeValues;
	APISetNodeValue::SetInForwardDesignResult(occView, nodeValues, toolsAnimationWidget->GetCurrentFrameIndex());

	if (!inForwardInfo.m_ColorScale.IsNull())
	{
		Graphic3d_Vec2i offset(0, Standard_Integer(600));
		context->SetTransformPersistence(inForwardInfo.m_ColorScale,
			new Graphic3d_TransformPers(Graphic3d_TMF_2d, Aspect_TOTP_LEFT_UPPER, offset));
		context->SetDisplayMode(inForwardInfo.m_ColorScale, 1, Standard_False);
		context->Display(inForwardInfo.m_ColorScale, Standard_True);
		return true;
	}
	return false;
}

// ============================================================
// 树节点点击处理（使用映射表 + 策略模式）
// ============================================================
void GFImportModelWidget::onTreeItemClicked(const QString& itemData)
{
	auto occView = GetOccView();
	if (!occView) 
	{
		return;
	}

	// 获取对应的属性页
	QWidget* propertyWidget = getPropertyWidget(itemData);
	if (!propertyWidget) 
	{
		return;
	}

	// 切换到对应的属性页
	m_PropertyStackWidget->setCurrentWidget(propertyWidget);

	auto rightStackedWidget = GetRightStackedWidget();
	// 根据节点类型执行特定的显示逻辑
	if (itemData == "Geometry" ||
		itemData == "PreReverseOptimization" ||
		itemData == "InReverseOptimization")
	{
		displayModelShape(occView);
		rightStackedWidget->hide();
	}
	else if (itemData == "Mesh")
	{
		displayMeshEdges(occView);
		m_meshPropertyWidget->UpdataPropertyInfo();
		rightStackedWidget->hide();
	}
	else if (itemData == "PreForwardDesign")
	{
		rightStackedWidget->show();
		rightStackedWidget->setCurrentIndex(0);
		if (!displayPreForwardDesignResult(occView))
		{
			displayModelShape(occView);
		}
	}
	else if (itemData == "InForwardDesign")
	{
		rightStackedWidget->show();
		rightStackedWidget->setCurrentIndex(1);
		if (!displayInForwardDesignResult(occView))
		{
			displayModelShape(occView);
		}
	}

	if (itemData == "Geometry")
	{
		m_geomPropertyWidget->UpdataPropertyInfo();
	}
}