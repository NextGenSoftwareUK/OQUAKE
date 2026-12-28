/* The client returns up to 95 display bytes. Keep all of them on screen,
 * including at the doubled console font scale used on non-Windows builds. */
#ifndef OASIS_CUP_PANEL_H
#define OASIS_CUP_PANEL_H
static void OQ_DrawCupPanel(cb_context_t *cbx, int w, int h, const char *status)
{
    static const char *controls[] = {
        "Clan entry: star cup clan <name>",
        "You: S Shared  M Cycle monsters  O PvP",
        "Clan: T Shared  A Cycle monsters  D PvP",
        "C Cup  B League  K Solo  N Hide  P Back",
        "Up: Phone   Left/Right: Adventures"
    };
    const byte gold[4] = {255, 212, 80, 255};
    const byte aqua[4] = {100, 235, 255, 255};
    float scale = OQ_UI_TEXT_SCALE;
    int width, height, x, y, i;
    if (w < 24 || h < 24) return;
    if (scale * 368 > w - 12) scale = (w - 12) / 368.0f;
    if (scale * 152 > h - 12) scale = (h - 12) / 152.0f;
    width = (int)(368 * scale);
    height = (int)(152 * scale);
    x = (w - width) / 2;
    y = (h - height) / 2;
    Draw_Fill(cbx, x, y, width, height, 0, 0.90f);
    OQ_DrawStrScale(cbx, x+8*scale, y+10*scale, scale, "PHASE SHIFT DEVICE | star phone", gold);
    if (!*status) status = "HUD hidden";
    for (i = 0; i < 3 && *status; ++i) {
        char line[45];
        int n = 0, space = 0, k;
        while (n < 44 && status[n]) {
            if (status[n] == ' ') space = n;
            ++n;
        }
        /* Leave room for the rest even if the message has very few spaces. */
        if (status[n] && status[n] != ' ' && space >= 26) n = space;
        for (k = 0; k < n; ++k) line[k] = status[k];
        line[n] = 0;
        OQ_DrawStrScale(cbx, x+8*scale, y+(30+i*12)*scale, scale, line, aqua);
        status += n;
        while (*status == ' ') ++status;
    }
    for (i = 0; i < 5; ++i)
        OQ_DrawStrScale(cbx, x+8*scale, y+(76+i*14)*scale, scale, controls[i], i == 3 ? gold : NULL);
}
#endif
