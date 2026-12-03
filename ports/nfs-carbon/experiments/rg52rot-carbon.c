/* NFSC links libdrm directly and looks up GBM/EGL/GLES at runtime. */
#include "../../rg52rot/rg52rot.c"

static int panel_fd = -1;
static uint32_t panel_id;

drmModeConnectorPtr drmModeGetConnector(int fd, uint32_t id)
{
    init_real();
    drmModeConnectorPtr (*get_connector)(int, uint32_t) =
        real_dlsym(RTLD_NEXT, "drmModeGetConnector");
    drmModeConnectorPtr connector = get_connector(fd, id);
    if (!g_on || !connector || connector->connector_type != DRM_MODE_CONNECTOR_DSI ||
        connector->connection != DRM_MODE_CONNECTED)
        return connector;

    for (int i = 0; i < connector->count_modes; i++) {
        drmModeModeInfo *mode = &connector->modes[i];
        if (mode->hdisplay != 720 || mode->vdisplay != 1280)
            continue;
        if (!g_portrait)
            LOG("DSI 720x1280: reported 1280x720");
        panel_fd = fd;
        panel_id = id;
        g_pw = mode->hdisplay;
        g_ph = mode->vdisplay;
        g_portrait = 1;
        swap_mode(mode);
    }
    return connector;
}

int drmModeSetCrtc(int fd, uint32_t crtc, uint32_t fb, uint32_t x, uint32_t y,
                  uint32_t *connectors, int count, drmModeModeInfoPtr mode)
{
    init_real();
    int (*set_crtc)(int, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t *, int,
                    drmModeModeInfoPtr) = real_dlsym(RTLD_NEXT, "drmModeSetCrtc");
    drmModeModeInfo physical;
    if (g_portrait && fd == panel_fd && count == 1 && connectors &&
        connectors[0] == panel_id && mode && mode->hdisplay == g_ph &&
        mode->vdisplay == g_pw) {
        physical = *mode;
        swap_mode(&physical);
        mode = &physical;
    }
    return set_crtc(fd, crtc, fb, x, y, connectors, count, mode);
}
