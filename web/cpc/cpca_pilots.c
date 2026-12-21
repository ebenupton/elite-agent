// (build-cpca.sh: PILOTS=1 for cpca, as run_sim and lab read it: every mode flies its own AI pilot models, as the page does)
#include <stdlib.h>
extern int g_pilots;
__attribute__((constructor)) static void pilots(void) { const char *e = getenv("PILOTS"); if (e) g_pilots = atoi(e); }
