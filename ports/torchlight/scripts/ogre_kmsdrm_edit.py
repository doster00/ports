"""OGRE 14.6 (build EGL "X11") para kmsdrm do dArkOS. Idempotente.
- TL1_EGL_KMSDRM=1: X11EGLSupport não abre X nem EGLDisplay no construtor (fica para a janela).
- EGLWindow (genérica) com currentGLContext=true adota display/superfície/contexto correntes (os do SDL
  sobre GBM); externalSwapFn/externalSwapArg (endereços) trocam quadros (SDL_GL_SwapWindow faz o page flip).
Uso: python3 ogre_kmsdrm_edit.py <checkout da ogre>"""
import sys, pathlib
R = pathlib.Path(sys.argv[1]) / "RenderSystems/GLSupport"
def edit(rel, pairs):
    p = R / rel; s = p.read_text()
    if "TL1" in s: return
    for old, new in pairs:
        assert s.count(old) == 1, (rel, old[:60])
        s = s.replace(old, new)
    p.write_text(s)

edit("include/EGL/OgreEGLSupport.h", [(
"        public:",
"        public:\n            // TL1: display adotado de um contexto corrente (kmsdrm)\n"
"            void adoptGLDisplay(EGLDisplay d) { mGLDisplay = d; initialiseExtensions(); }")])

edit("include/EGL/OgreEGLWindow.h", [(
"        protected:",
"        protected:\n            // TL1: troca de quadros externa (kmsdrm)\n"
"            void (*mExternalSwapFn)(void*) = nullptr;\n            void* mExternalSwapArg = nullptr;")])

edit("src/EGL/X11/OgreX11EGLSupport.cpp", [
("#include \"OgreX11EGLSupport.h\"", "#include \"OgreX11EGLSupport.h\"\n#include <cstdlib>"),
("""        // A connection that might be shared with the application for GL rendering:
        mGLDisplay = getGLDisplay();""",
"""        if (std::getenv("TL1_EGL_KMSDRM"))
        {
            // TL1 kmsdrm: sem X; o EGLDisplay vem do contexto do SDL na criação da janela
            mNativeDisplay = EGL_DEFAULT_DISPLAY;
            mCurrentMode.width = 0; mCurrentMode.height = 0; mCurrentMode.refreshRate = 0;
            mVideoModes.push_back(mCurrentMode);
            mOriginalMode = mCurrentMode;
            return;
        }
        // A connection that might be shared with the application for GL rendering:
        mGLDisplay = getGLDisplay();"""),
("""    X11EGLSupport::~X11EGLSupport()
    {
        if (mNativeDisplay)""",
"""    X11EGLSupport::~X11EGLSupport()
    {
        if (std::getenv("TL1_EGL_KMSDRM"))
            return; // o display e o contexto são do SDL
        if (mNativeDisplay)"""),
("""        if (!mNativeDisplay)
        {
            mNativeDisplay = getXDisplay(""",
"""        if (!mNativeDisplay && !std::getenv("TL1_EGL_KMSDRM"))
        {
            mNativeDisplay = getXDisplay("""),
("""        if (!mGLDisplay)
        {
            if(!mNativeDisplay)""",
"""        if (!mGLDisplay && std::getenv("TL1_EGL_KMSDRM"))
        {
            mGLDisplay = eglGetCurrentDisplay();
            if (mGLDisplay == EGL_NO_DISPLAY)
                OGRE_EXCEPT(Exception::ERR_RENDERINGAPI_ERROR, "TL1_EGL_KMSDRM: no current EGL display");
            eglInitialize(mGLDisplay, &mEGLMajor, &mEGLMinor);
            return mGLDisplay;
        }
        if (!mGLDisplay)
        {
            if(!mNativeDisplay)"""),
])

edit("src/EGL/OgreEGLWindow.cpp", [
("""        if (mClosed || mIsExternalGLControl)
        {
            return;
        }
        mContext->setCurrent();""",
"""        if (mClosed || mIsExternalGLControl)
        {
            return;
        }
        if (mExternalSwapFn)
        {
            mExternalSwapFn(mExternalSwapArg); // TL1: SDL_GL_SwapWindow (page flip GBM)
            return;
        }
        mContext->setCurrent();"""),
("""        mEglConfig = mGLSupport->selectGLConfig(minAttribs, maxAttribs);
        mEglDisplay = mGLSupport->getGLDisplay();""",
"""        if (miscParams)
        {
            NameValuePairList::const_iterator opt = miscParams->find("currentGLContext");
            if (opt != miscParams->end() && StringConverter::parseBool(opt->second))
            {
                // TL1: adota display, superfície e contexto correntes (SDL kmsdrm sobre GBM)
                ::EGLContext cur = eglGetCurrentContext();
                if (!cur)
                    OGRE_EXCEPT(Exception::ERR_RENDERINGAPI_ERROR,
                                "currentGLContext was specified with no current GL context", "EGLWindow::create");
                mEglDisplay = eglGetCurrentDisplay();
                mGLSupport->adoptGLDisplay(mEglDisplay);
                mEglSurface = eglGetCurrentSurface(EGL_DRAW);
                EGLint cfgId = 0, n = 0;
                eglQueryContext(mEglDisplay, cur, EGL_CONFIG_ID, &cfgId);
                EGLint cfgAttr[] = {EGL_CONFIG_ID, cfgId, EGL_NONE};
                eglChooseConfig(mEglDisplay, cfgAttr, &mEglConfig, 1, &n);
                EGLint w = int(width), h = int(height);
                eglQuerySurface(mEglDisplay, mEglSurface, EGL_WIDTH, &w);
                eglQuerySurface(mEglDisplay, mEglSurface, EGL_HEIGHT, &h);
                if ((opt = miscParams->find("externalSwapFn")) != miscParams->end())
                    mExternalSwapFn = (void (*)(void*))StringConverter::parseSizeT(opt->second);
                if ((opt = miscParams->find("externalSwapArg")) != miscParams->end())
                    mExternalSwapArg = (void*)StringConverter::parseSizeT(opt->second);
                mContext = createEGLContext(cur);
                mIsExternalGLControl = false;
                mIsFullScreen = true;
                mName = name;
                mWidth = w;
                mHeight = h;
                finaliseWindow();
                return;
            }
        }

        mEglConfig = mGLSupport->selectGLConfig(minAttribs, maxAttribs);
        mEglDisplay = mGLSupport->getGLDisplay();"""),
])
# start() roda antes da janela: sem display ainda no kmsdrm; extensões lidas ao adotar o display
edit("src/EGL/OgreEGLSupport.cpp", [
("#include <EGL/eglext.h>", "#include <EGL/eglext.h>\n#include <cstdlib> // TL1"),
("""            "******************************");
        initialiseExtensions();""",
"""            "******************************");
        if (!mGLDisplay && std::getenv("TL1_EGL_KMSDRM"))
            return; // TL1 kmsdrm: adoptGLDisplay() lê as extensões
        initialiseExtensions();"""),
("""    void EGLSupport::stop()
    {
        if (mGLDisplay)""",
"""    void EGLSupport::stop()
    {
        if (mGLDisplay && !std::getenv("TL1_EGL_KMSDRM")) // TL1: display do SDL"""),
])
print("ok")
