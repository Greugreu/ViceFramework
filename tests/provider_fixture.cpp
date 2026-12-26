// SPDX-License-Identifier: MPL-2.0
#include "viceframework_provider.h"
// Data-only VISE plugin stand-in, never shipped as a runtime dependency.
extern "C" {
__declspec(dllexport) vf_provider_table_v1 vf_garments_v1 = {
    VF_PROVIDER_MAGIC,
    sizeof(vf_provider_table_v1),
    VF_PROVIDER_READY,
    1,
    0x0059fb7f,
    {{"sample.dunes.long", 0xbb11cc22, VF_ACTOR_LUCIA, 0x22222222, 0x0059fb7f, 0xcc000001, 0x22222222,
      VF_PROVIDER_EARLY_KIT}}};
}
