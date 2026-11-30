#include "avis_hc.h"

ConstEntry*  g_consts      = NULL;
int          g_constCount  = 0;
TypeEntry*   g_types       = NULL;
int          g_typeCount   = 0;
StructEntry* g_structs     = NULL;
int          g_structCount = 0;
FieldEntry*  g_fields      = NULL;
int          g_fieldCount  = 0;
FuncEntry*   g_funcs       = NULL;
int          g_funcCount   = 0;

static char g_vcvarsCmd[MAX_PATH * 2] = {0};

static void InitMsvcToolchain(void) {
    if (system("where cl.exe >nul 2>&1") == 0) {
        *g_vcvarsCmd = 0;
        return;
    }

    char progFilesX86[MAX_PATH] = {0};
    if (!GetEnvironmentVariableA("ProgramFiles(x86)", progFilesX86, sizeof(progFilesX86))) {
        strcpy(progFilesX86, "C:\\Program Files (x86)");
    }

    char vswherePath[MAX_PATH];
    snprintf(vswherePath, sizeof(vswherePath), "%s\\Microsoft Visual Studio\\Installer\\vswhere.exe", progFilesX86);
    if (GetFileAttributesA(vswherePath) == INVALID_FILE_ATTRIBUTES) return;

    char queryCmd[MAX_PATH * 2];
    snprintf(queryCmd, sizeof(queryCmd),
        "\"\"%s\" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath\"",
        vswherePath);

    FILE* pipe = _popen(queryCmd, "r");
    if (!pipe) return;

    char vsInstallPath[MAX_PATH] = {0};
    if (fgets(vsInstallPath, sizeof(vsInstallPath), pipe)) {
        char* nl = strpbrk(vsInstallPath, "\r\n");
        if (nl) *nl = 0;
    }
    _pclose(pipe);

    if (*vsInstallPath != 0) {
        char vcvarsPath[MAX_PATH];
        snprintf(vcvarsPath, sizeof(vcvarsPath), "%s\\VC\\Auxiliary\\Build\\vcvars64.bat", vsInstallPath);
        if (GetFileAttributesA(vcvarsPath) != INVALID_FILE_ATTRIBUTES) {
            snprintf(g_vcvarsCmd, sizeof(g_vcvarsCmd), "call \"%s\" >nul 2>&1 && ", vcvarsPath);
        }
    }
}

static int RunMsvcCommand(const char* command) {
    char fullCmd[MAX_PATH * 4];
    snprintf(fullCmd, sizeof(fullCmd), "cmd.exe /c \"%s%s\"", g_vcvarsCmd, command);
    return system(fullCmd);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("Usage: avis_hc.exe <header.h> [output_dir]\n");
        return 1;
    }

    const char* headerArg = *(argv + 1);
    const char* outDir = (argc >= 3) ? *(argv + 2) : ".";

    InitMsvcToolchain();

    const char* slash1 = strrchr(headerArg, 92);
    const char* slash2 = strrchr(headerArg, '/');
    const char* fileOnly = slash1 ? slash1 + 1 : (slash2 ? slash2 + 1 : headerArg);
    char baseName[MAX_PATH];
    strncpy(baseName, fileOnly, sizeof(baseName) - 1);
    baseName[sizeof(baseName) - 1] = 0;
    char* dot = strrchr(baseName, '.');
    if (dot) *dot = 0;

    g_consts  = (ConstEntry*)calloc(MAX_CONSTS, sizeof(ConstEntry));
    g_types   = (TypeEntry*)calloc(MAX_TYPES, sizeof(TypeEntry));
    g_structs = (StructEntry*)calloc(MAX_STRUCTS, sizeof(StructEntry));
    g_fields  = (FieldEntry*)calloc(MAX_FIELDS, sizeof(FieldEntry));
    g_funcs   = (FuncEntry*)calloc(MAX_FUNCS, sizeof(FuncEntry));

    char probeC[MAX_PATH], ppTxt[MAX_PATH], genC[MAX_PATH], defFile[MAX_PATH], outDll[MAX_PATH], logPath[MAX_PATH];
    snprintf(probeC,  sizeof(probeC),  "%s\\%s_probe.c",  outDir, baseName);
    snprintf(ppTxt,   sizeof(ppTxt),   "%s\\%s_pp.txt",     outDir, baseName);
    snprintf(genC,    sizeof(genC),    "%s\\%s_meta.c",   outDir, baseName);
    snprintf(defFile, sizeof(defFile), "%s\\%s_hdr.def",  outDir, baseName);
    snprintf(outDll,  sizeof(outDll),  "%s\\%s_hdr.dll",  outDir, baseName);
    snprintf(logPath, sizeof(logPath), "%s\\%s_build.log",outDir, baseName);

    FILE* pf = fopen(probeC, "w");
    if (!pf) return 1;
    fprintf(pf, "#define UNICODE\n#define _UNICODE\n");
    if (strchr(headerArg, 92) || strchr(headerArg, '/')) {
        fprintf(pf, "#include \"%s\"\n", headerArg);
    } else {
        fprintf(pf, "#include <%s>\n", headerArg);
    }
    fclose(pf);

    printf("[AVIS Header Compiler] Preprocessing %s...\n", headerArg);
    char cmd[MAX_PATH * 4];
    snprintf(cmd, sizeof(cmd), "cl.exe /nologo /EP /d1PP \"%s\" > \"%s\" 2>\"%s\"", probeC, ppTxt, logPath);
    if (RunMsvcCommand(cmd) != 0) {
        printf("[ERROR] Failed to preprocess %s. See %s\n", headerArg, logPath);
        return 1;
    }

    ParsePreprocessedFile(ppTxt);

    if (!EmitHeaderDllFiles(headerArg, outDir, baseName, defFile, genC, outDll, logPath, RunMsvcCommand)) {
        return 1;
    }

    DeleteFileA(probeC);
    DeleteFileA(ppTxt);
    DeleteFileA(logPath);
    char objTmp[MAX_PATH], expTmp[MAX_PATH], libTmp[MAX_PATH];
    snprintf(objTmp, sizeof(objTmp), "%s\\%s_meta.obj", outDir, baseName);
    snprintf(expTmp, sizeof(expTmp), "%s\\%s_hdr.exp",  outDir, baseName);
    snprintf(libTmp, sizeof(libTmp), "%s\\%s_hdr.lib",  outDir, baseName);
    DeleteFileA(objTmp);
    DeleteFileA(expTmp);
    DeleteFileA(libTmp);

    printf("[DONE] Ready-to-use DLL + DEF compiled: %s (%s)\n", outDll, defFile);
    return 0;
}
