// TranslateToPgSolids.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#define INITIALIZE_A3D_API
#include <A3DSDKIncludes.h>
#include "hoops_license.h"

#include "common.hpp"

#include "pg/pgapi.h"
#include "pg/pgrender.h" // include this before the bridge as it defines some macros 
#include "pg/pgmacros.h"
#include "pgwindow/IWindow.h"
#include <vector> // for std::vectorn include before the bridge
#include "ExchangePolygonicaBridge.h"


#include <string>

#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>

A3DPolygonicaOptions pgOpts;

static MY_CHAR acSrcFileName[_MAX_PATH * 2];

static void handle_pg_error(PTStatus status, char* err_string)
{
	PTStatus status_code;
	PTStatus err_code;
	PTStatus func_code;
	/* The status is made up of 3 parts */
	status_code = PM_STATUS_FROM_API_ERROR_CODE(status);
	func_code = PM_FN_FROM_API_ERROR_CODE(status);
	err_code = PM_ERR_FROM_API_ERROR_CODE(status);
	if (status_code & PV_STATUS_BAD_CALL)
	{
		printf("PG:BAD_CALL: Function %d Error %d: %s\n", func_code, err_code, err_string);
	}
	if (status_code & PV_STATUS_MEMORY)
	{
		printf("PG:MEMORY: Function %d Error %d: %s\n", func_code, err_code, err_string);
	}
	if (status_code & PV_STATUS_EXCEPTION)
	{
		printf("PG:EXCEPTION: Function %d Error %d: %s\n", func_code, err_code, err_string);
	}
	if (status_code & PV_STATUS_FILE_IO)
	{
		printf("PG:FILE I/0: Function %d Error %d: %s\n", func_code, err_code, err_string);
	}
	if (status_code & PV_STATUS_INTERRUPT)
	{
		printf("PG:INTERRUPT: Function %d Error %d: %s\n",
			func_code, err_code, err_string);
	}
	if (status_code & PV_STATUS_INTERNAL_ERROR)
	{
		printf("PG:INTERNAL_ERROR: Function %d Error %d: %s\n",
			func_code, err_code, err_string);
	}
}

void print_name(std::string str, A3D_log_level level)
{
	printf("%s  %d\n", str.c_str(), level);
}


static PTEntityGroup findRegionFromFaceAppData(PTFace face)
{
	PTSolid solid = PFEntityGetEntityProperty(face, PV_FACE_PROP_SOLID);
	PTEnvironment env = PFEntityGetEntityProperty(solid, PV_SOLID_PROP_ENVIRONMENT);
	PTEntityGroup region = PV_ENTITY_NULL; 

	
	void* topoFace = PFEntityGetPointerProperty(face, PV_FACE_PROP_APP_SURFACE);
	// Use a category to find all the faces with the same topoface, and highlight them

	PTCategoryOpts options;
	PMInitCategoryOpts(&options);
	options.fn_face = face_in_category_cb;
	options.app_data = (PTPointer)topoFace;

	PTCategory category;
	PFCategoryCreate(env, PV_CRITERION_CALLBACK, &options, &category);

	PFEntityGroupCreate(env, &region);
	PFEntityGroupCreateFromCategory(solid, category, &region);
	PFCategoryDestroy(category);

	return region;
}

static const char* SurfaceTypeName(A3DEEntityType eType)
{
	switch (eType)
	{
	case kA3DTypeSurfPlane:       return "plane";
	case kA3DTypeSurfCylinder:    return "cylinder";
	case kA3DTypeSurfCone:        return "cone";
	case kA3DTypeSurfSphere:      return "sphere";
	case kA3DTypeSurfTorus:       return "torus";
	case kA3DTypeSurfNurbs:       return "NURBS";
	case kA3DTypeSurfRevolution:  return "surface of revolution";
	case kA3DTypeSurfExtrusion:   return "extrusion";
	case kA3DTypeSurfRuled:       return "ruled";
	case kA3DTypeSurfOffset:      return "offset";
	case kA3DTypeSurfPipe:        return "pipe";
	case kA3DTypeSurfCylindrical: return "cylindrical";
	case kA3DTypeSurfFromCurves:  return "from curves";
	case kA3DTypeSurfTransform:   return "transformed";
	case kA3DTypeSurfBlend01:     return "blend (type 1)";
	case kA3DTypeSurfBlend02:     return "blend (type 2)";
	case kA3DTypeSurfBlend03:     return "blend (type 3)";
	case kA3DTypeSurfBlend04:     return "blend (type 4)";
	default:                      return "unknown";
	}
}

// Called when the user selects a face: recovers the Exchange face that the
// Polygonica face was imported from and reports it on the console.
//  - PolyBrep face: the number of triangles in the source face, and whether the
//    whole representation item is a single mesh (one face)
//  - B-rep face: the type of its CAD surface (when the B-rep topology was imported)
static void OnSelection(PTFace face)
{
	A3DPGFaceInfo info;
	if (A3DPGGetFaceInfoFromPTFace(pgOpts, face, &info) != A3D_SUCCESS)
	{
		printf("Selected face was not created by the bridge\n");
		return;
	}

	// Read the representation item's tessellation to recover the source face
	A3DRiRepresentationItemData sRiData;
	A3D_INITIALIZE_DATA(A3DRiRepresentationItemData, sRiData);
	A3DTess3DData sTessData;
	A3D_INITIALIZE_DATA(A3DTess3DData, sTessData);
	bool bHaveTess = (A3DRiRepresentationItemGet(info.m_pRepItem, &sRiData) == A3D_SUCCESS) &&
	                 (sRiData.m_pTessBase != NULL) &&
	                 (A3DTess3DGet(sRiData.m_pTessBase, &sTessData) == A3D_SUCCESS);
	A3DUns32 uiFaceCount = bHaveTess ? sTessData.m_uiFaceTessSize : 0;

	if (info.m_eKind == A3DPGFaceKind::PolyBrepFace)
	{
		// Count the source face's triangles, converting fans and strips
		// exactly as the bridge did when creating the solid
		unsigned uiTriangles = 0;
		if (bHaveTess)
		{
			std::vector<unsigned> vertexIndices;
			std::vector<PTInt32> normalIndices, textureIndices;
			if (indices_per_face_as_triangles(sTessData, info.m_uiTessFaceIndex,
			                                  vertexIndices, normalIndices, textureIndices, nullptr) == A3D_SUCCESS)
			{
				uiTriangles = (unsigned)(vertexIndices.size() / 3);
			}
		}

		printf("Selected PolyBrep face %u of %u: %u triangles\n",
		       info.m_uiTessFaceIndex + 1, uiFaceCount, uiTriangles);
		if (uiFaceCount == 1)
		{
			printf("  Note: this representation item is a single mesh (one face for the whole mesh)\n");
		}
	}
	else
	{
		printf("Selected B-rep face %u of %u: ",
		       info.m_uiTessFaceIndex + 1, uiFaceCount);
		if (info.m_pTopoFace != NULL)
		{
			A3DTopoFaceData sFaceData;
			A3D_INITIALIZE_DATA(A3DTopoFaceData, sFaceData);
			if (A3DTopoFaceGet(info.m_pTopoFace, &sFaceData) == A3D_SUCCESS)
			{
				A3DEEntityType eSurfType = kA3DTypeUnknown;
				A3DEntityGetType(sFaceData.m_pSurface, &eSurfType);
				printf("%s surface\n", SurfaceTypeName(eSurfType));
				A3DTopoFaceGet(NULL, &sFaceData);
			}
			else
			{
				printf("the CAD face could not be read\n");
			}
		}
		else
		{
			printf("no CAD surface (imported with --tess-only, or topology did not match the tessellation)\n");
		}
	}

	if (bHaveTess)
	{
		A3DTess3DGet(NULL, &sTessData);
	}
	A3DRiRepresentationItemGet(NULL, &sRiData);
}


#ifdef _WIN32
std::wstring getHOOPSExchangeLibraryPathW()
{
	wchar_t* pInstallDir = _wgetenv(L"HEXCHANGE_INSTALL_DIR");
	if (pInstallDir == nullptr) {
		return L"";
	}
	std::wstring wEnv(pInstallDir);
	std::wstring wBin(L"\\bin\\win64_v142"); // this path relates to VS2019 64 bit platform
	std::wstring wPath = wEnv + wBin;
	return wPath;
}
#endif

std::string getHOOPSExchangeLibraryPathA()
{
	char* pInstallDir = getenv("HEXCHANGE_INSTALL_DIR");
	if (pInstallDir == nullptr) {
		return "";
	}
	std::string aEnv(pInstallDir);
#ifdef __APPLE__
	std::string aBin("/bin/macos"); // macOS
#else
	std::string aBin("/bin/linux64"); // Linux 64 bit platform
#endif
	std::string aPath = aEnv + aBin;
	return aPath;
}



#ifdef _WIN32
int wmain(A3DInt32 iArgc, A3DUniChar** ppcArgv)
#else
int main(A3DInt32 iArgc, char** ppcArgv)
#endif
{
    //
    // ### COMMAND LINE ARGUMENTS
    //
    // TranslateToPgSolids <input CAD file> [--geom-and-tess | --tess-only]
    //   --geom-and-tess  Read exact geometry and tessellation (default). B-rep faces are
    //                    linked to their CAD surfaces, so they can be queried.
    //   --tess-only      Read tessellation only. Faster, but B-rep faces have no CAD surface.
    A3DEReadGeomTessMode eReadMode = A3DEReadGeomTessMode::kA3DReadGeomAndTess;
    bool bHaveInput = false;
    bool bBadArgs = false;
    for (A3DInt32 i = 1; i < iArgc; i++)
    {
        if (MY_STRCMP(ppcArgv[i], "--tess-only") == 0)
        {
            eReadMode = A3DEReadGeomTessMode::kA3DReadTessOnly;
        }
        else if (MY_STRCMP(ppcArgv[i], "--geom-and-tess") == 0)
        {
            eReadMode = A3DEReadGeomTessMode::kA3DReadGeomAndTess;
        }
        else if (ppcArgv[i][0] == '-' && ppcArgv[i][1] == '-')
        {
            MY_PRINTF2("Unknown option: %s\n", ppcArgv[i]);
            bBadArgs = true;
        }
        else if (!bHaveInput)
        {
            MY_STRCPY(acSrcFileName, ppcArgv[i]);
            bHaveInput = true;
        }
        else
        {
            MY_PRINTF2("Unexpected argument: %s\n", ppcArgv[i]);
            bBadArgs = true;
        }
    }

    if (!bHaveInput || bBadArgs)
    {
        MY_PRINTF2("Usage:\n %s <input CAD file> [--geom-and-tess | --tess-only]\n", ppcArgv[0]);
        MY_PRINTF("  --geom-and-tess  Read exact geometry and tessellation (default)\n");
        MY_PRINTF("  --tess-only      Read tessellation only (B-rep faces have no CAD surface)\n");
        return A3D_ERROR;
    }

    if (eReadMode == A3DEReadGeomTessMode::kA3DReadTessOnly)
    {
        MY_PRINTF("Import mode: tessellation only\n");
    }
    else
    {
        MY_PRINTF("Import mode: geometry and tessellation\n");
    }

	//
	// ### Initialize HOOPS Exchange
	//

#ifdef _WIN32
	std::wstring whexPath = getHOOPSExchangeLibraryPathW();
	if ( whexPath.empty() )
	{
		MY_PRINTF("Please set the HEXCHANGE_INSTALL_DIR environment variable to point to your HOOPS Exchange installation directory.\n");
		return A3D_ERROR;
	}
	A3DSDKHOOPSExchangeLoader sHoopsExchangeLoader(whexPath.c_str(), HOOPS_LICENSE);
#else
	std::string hexPath = getHOOPSExchangeLibraryPathA();
	if ( hexPath.empty() )
	{
		MY_PRINTF("Please set the HEXCHANGE_INSTALL_DIR environment variable to point to your HOOPS Exchange installation directory.\n");
		return A3D_ERROR;
	}
	A3DSDKHOOPSExchangeLoader sHoopsExchangeLoader(hexPath.c_str(), HOOPS_LICENSE);
#endif
    CHECK_RET(sHoopsExchangeLoader.m_eSDKStatus);

	//
	// ### Initialize Polygonica
	//
	PTStatus status;

	PTInitialiseOpts initialise_options;
	PMInitInitialiseOpts(&initialise_options);
	status = PFInitialise(PV_LICENSE, &initialise_options);
	if (status != PV_STATUS_OK)
	{
		handle_pg_error(status, (char * )"PFInitialise");
		return status;
	}
	
	PTEnvironmentOpts env_options;
	PMInitEnvironmentOpts(&env_options);
	
	status = PFEnvironmentCreate(&env_options, &pgOpts.m_Environment);

	if (status != PV_STATUS_OK) return status;

	PFEntitySetPointerProperty(pgOpts.m_Environment, PV_ENV_PROP_ERROR_REPORT_CB, (PTPointer) handle_pg_error);

	// Create a window to render into 
	auto windowManager = CreatePlatformWindow();
	WindowHandle window = windowManager->Create("TranslateToPgSolids", 100, 100, 1200, 900);
	PTDrawable drawable = PV_ENTITY_NULL;
	if (!window || windowManager->DrawableCreate(pgOpts.m_Environment, window, NULL, &drawable) != PV_STATUS_OK)
	{
		MY_PRINTF("Failed to create the window.\n");
		return A3D_ERROR;
	}

	status = PFWorldCreate(pgOpts.m_Environment, NULL, &pgOpts.m_World);
	if (status != PV_STATUS_OK)
	{
		handle_pg_error(status, (char*)"PFWorldCreate");
		return status;
	}

    //
    // ### PROCESS SAMPLE CODE
    //

	//
	//  HOOPS Exchange CAD Import
	//
	A3DImport sImport(acSrcFileName);
	sImport.m_sLoadData.m_sGeneral.m_eReadGeomTessMode = eReadMode;

	const A3DStatus iRet = sHoopsExchangeLoader.Import(sImport);
	CHECK_RET(iRet);

	//
	//  Create  Polygonica Entities from imported CAD Model
	//
	int bridgeStatus = A3DModelCreatePGWorld(sHoopsExchangeLoader.m_psModelFile, pgOpts);
	if (bridgeStatus != A3D_SUCCESS)
	{
		MY_PRINTF2("A3DModelCreatePGWorld returned error %d\n", bridgeStatus);
		return bridgeStatus;
	}

	//
	// Setup up view for Poloygonica graphics display
	//
	PTViewport vp = PV_ENTITY_NULL;
	PTPoint vp_from = { 1.0, 0.8, 0.6 };
	PTPoint vp_to = { 0.0, 0.0, 0.0 };
	PTVector vp_up = { 0.0, 0.0, 1.0 };
	status = PFViewportCreate(pgOpts.m_World, &vp);
	if (status != PV_STATUS_OK)
	{
		handle_pg_error(status, (char*)"PFViewportCreate");
		return status;
	}
	status = PFViewportSetPinhole(vp, vp_from, vp_to, vp_up, PV_PROJ_PERSPECTIVE, 50.0);
	PTBounds bounds;
	PFEntityGetBoundsProperty(pgOpts.m_World, PV_WORLD_PROP_BOUNDS, bounds);
	status = PFViewportFit(vp, bounds);
	status = windowManager->Register(window, drawable, vp);

	// Print entity paths
	for (size_t i = 0; i < pgOpts.m_entities.size(); i++)
	{
		std::vector<void*>* path = (std::vector<void*> *)pgOpts.m_paths[pgOpts.m_entities[i]];
		for (size_t j = 0; j < path->size(); j++)
		{
			A3DEEntityType eType = kA3DTypeUnknown;
			void* pNode = path->at(j);
			A3DEntityGetType(pNode, &eType);
			if (eType == kA3DTypeAsmProductOccurrence)
			{
				std::string name;
				A3DGetName(pNode, name, print_name);
				printf("%s | ", name.c_str());
			}
		}
		printf("\n");
	}

	//
	// Pick and highlight CAD faces until the user presses a key or closes the window
	//

	/* Render style for highlighted faces, created once */
	double blue[3] = { 0.0, 0.0, 0.8 };
	PTPolygonStyle poly_style = PV_ENTITY_NULL;
	PTRenderStyle render_style = PV_ENTITY_NULL;
	PFPolygonStyleCreate(pgOpts.m_Environment, &poly_style);
	PFEntitySetColourProperty(poly_style, PV_PSTYLE_PROP_COLOUR, PV_COLOUR_DOUBLE_RGB_ARRAY, blue);
	PFEntitySetNat32Property(poly_style, PV_PSTYLE_PROP_TRANSPARENCY, 0);
	PFEntitySetBooleanProperty(poly_style, PV_PSTYLE_PROP_2_SIDES, TRUE);
	PFRenderStyleCreate(pgOpts.m_Environment, &render_style);
	PFEntitySetEntityProperty(render_style, PV_RSTYLE_PROP_POLYGON_STYLE, poly_style);
	PFPolygonStyleDestroy(poly_style);

	PTHighlight highlight = PV_ENTITY_NULL;
	PTEntityGroup highlightedRegion = PV_ENTITY_NULL;

	for (;;)
	{
		PTNat32 mouse_x = 0, mouse_y = 0;
		// Mouse returns 0 for a double-click, and a non-zero value when the user quits
		if (windowManager->Mouse("Double click to select a face, press any key to exit", &mouse_x, &mouse_y) != 0)
			break;

		PTPick pick = PV_ENTITY_NULL;
		status = PFPickCreateFromScreen(drawable, vp, mouse_x, mouse_y, &pick);
		if (status != PV_STATUS_OK)
			continue;

		PTEntityGroup entityGroup = PV_ENTITY_NULL;
		status = PFPickEntityGroup(pick, PV_PICK_TARGET_FACE, NULL, &entityGroup);
		PFPickDestroy(pick);
		if (status != PV_STATUS_OK || entityGroup == PV_ENTITY_NULL)
			continue;

		PTEntityList list = PV_ENTITY_NULL;
		PFEntityCreateEntityList(entityGroup, PV_ENTITY_TYPE_FACE, NULL, &list);
		PTFace face = PFEntityListGetFirst(list);
		PFEntityListDestroy(list, 0);

		if (face)
		{
			// Report the Exchange face the selected Polygonica face was imported from
			OnSelection(face);

			// Highlight every polygon that belongs to the same CAD face
			PTSolid solid = PFEntityGetEntityProperty(face, PV_FACE_PROP_SOLID);
			PTEntityGroup selectedRegion = findRegionFromFaceAppData(face);
			PTHighlight newHighlight = PV_ENTITY_NULL;
			if (PFHighlightCreate(solid, selectedRegion, &newHighlight) == PV_STATUS_OK)
			{
				// Replace the previous highlight
				if (highlight != PV_ENTITY_NULL)
					PFHighlightDestroy(highlight);
				if (highlightedRegion != PV_ENTITY_NULL)
					PFEntityGroupDestroy(highlightedRegion);
				highlight = newHighlight;
				highlightedRegion = selectedRegion;
				PFEntitySetEntityProperty(highlight, PV_HLIGHT_PROP_STYLE, render_style);
			}
			else
			{
				PFEntityGroupDestroy(selectedRegion);
			}
		}

		PFEntityGroupDestroy(entityGroup);
	}

	//
	// ### CLEAN UP
	//
	if (highlight != PV_ENTITY_NULL)
		PFHighlightDestroy(highlight);
	if (highlightedRegion != PV_ENTITY_NULL)
		PFEntityGroupDestroy(highlightedRegion);
	PFRenderStyleDestroy(render_style);
	PFViewportDestroy(vp);
	PFDrawableDestroy(drawable);
	windowManager->Destroy(window);

	A3DDestroyBridgeData(pgOpts);
	status = PFWorldDestroy(pgOpts.m_World);

	if (pgOpts.m_Environment)
		PFEnvironmentDestroy(pgOpts.m_Environment);

	PFTerminate();

    return 0;
}