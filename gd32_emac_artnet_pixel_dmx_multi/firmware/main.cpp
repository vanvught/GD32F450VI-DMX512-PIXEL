/**
 * @file main.cpp
 *
 */
/* Copyright (C) 2022-2026 by Arjan van Vught mailto:info@gd32-dmx.org
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:

 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.

 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#pragma GCC push_options
#pragma GCC optimize("O2")
#pragma GCC optimize("no-tree-loop-distribute-patterns")

#include <cstdint>

#include "board.h"
#include "watchdog.h"
#include "network.h"
#include "displayudf.h"
#include "json/displayudfparams.h"
#include "dmxnodenode.h"
#include "dmxnodemsgconst.h"
#ifdef ARTNET_HAVE_TRIGGER
#include "artnettriggerhandler.h"
#endif // ARTNET_HAVE_TRIGGER
#include "common/utils/utils_flags.h"
#include "firmware/pixeldmx/show.h"
#include "pixeltype.h"
#include "pixeltestpattern.h"
#include "json/pixeldmxparams.h"
#include "pixeldmxmulti.h"
#include "json/dmxsendparams.h"
#include "dmxsend.h"
#include "dmxnodewith4.h"
#ifdef NODE_SHOWFILE
#include "showfile.h"
#endif // NODE_SHOWFILE
#include "remoteconfig.h"
#include "configstore.h"
#include "firmware/firmwareversion.h"
#include "software_version.h"

namespace board {
void RebootHandler() {
    PixelDmxMulti::Get().Blackout();
    Dmx::Get()->Blackout();
    ArtNetNode::Get()->Stop();
}
} // namespace board

int main() // NOLINT
{
    board::Init();
    DisplayUdf display;
    ConfigStore config_store;
    network::Init();
    FirmwareVersion fw(kSoftwareVersion, __DATE__, __TIME__);

    fw.Print("Art-Net 4 Pixel controller {" STR(CONFIG_DMXNODE_PIXEL_MAX_PORTS) " Ports / 2x DMX}");

    DmxNodeNode dmxnode_node;

    // Pixel - 64 Universes
    PixelDmxMulti pixeldmx_multi;
    PixelTestPattern pixeltest_pattern(pixelpatterns::Pattern::kNone, CONFIG_DMXNODE_PIXEL_MAX_PORTS);

    json::PixelDmxParams pixeldmx_params;
    pixeldmx_params.Load();
    pixeldmx_params.Set();

    const auto kPixelActivePorts = pixeldmx_multi.GetOutputPorts();
    const auto kTestPattern = pixeltest_pattern.GetPattern();

    // DMX - 2 Universes
    Dmx dmx;

    json::DmxSendParams dmxparams;
    dmxparams.Load();
    dmxparams.Set();

    uint32_t dmx_universes = 0;

    for (uint32_t port_index = dmxnode::kDmxportOffset; port_index < dmxnode::kMaxPorts; port_index++) {
        const auto kDmxPortIndex = port_index - dmxnode::kDmxportOffset;

        if (dmxnode_node.PortDirection(port_index) == dmxnode::Direction::kOutput) {
            dmx.SetPortDirection(kDmxPortIndex, dmx::Direction::kOutput, false);
            dmx_universes++;
        }
    }

    DmxSend dmx_send;

    // DmxNodeWith4

    DmxNodeWith4<CONFIG_DMXNODE_DMX_PORT_OFFSET> dmxNode((PixelTestPattern::Instance().GetPattern() != pixelpatterns::Pattern::kNone) ? nullptr : &pixeldmx_multi, (dmx_universes != 0) ? &dmx_send : nullptr);
    dmxNode.Print();

#ifdef ARTNET_HAVE_TRIGGER
    ArtNetTriggerHandler triggerHandler(&dmxNode, &pixeldmx_multi);
#endif // ARTNET_HAVE_TRIGGER

    dmxnode_node.SetOutput(&dmxNode);

#ifdef NODE_SHOWFILE
    ShowFile showfile;
    showfile.Print();
#endif // NODE_SHOWFILE

    dmxnode_node.Print();

    display.SetTitle("ArtNet 4 Pixel %ux%u", kPixelActivePorts, pixeldmx_multi.GetCount());
    display.Set(2, displayudf::Labels::kVersion);
    display.Set(3, displayudf::Labels::kIp);
    display.Set(4, displayudf::Labels::kDefaultGateway);
    display.Set(5, displayudf::Labels::kHostname);

    json::DisplayUdfParams displayudf_params;
    displayudf_params.Load();
    displayudf_params.SetAndShow();

    common::firmware::pixeldmx::Show(7, kTestPattern);

    RemoteConfig remote_config(remoteconfig::Output::PIXEL, dmxnode_node.GetActiveOutputPorts());

    display.TextStatus(DmxNodeMsgConst::kStart, ansi::Colours::Colour::kYellow);

    dmxnode_node.Start();

    display.TextStatus(DmxNodeMsgConst::kStarted, ansi::Colours::Colour::kGreen);

    watchdog::Init();

    for (;;) {
        watchdog::Feed();
        network::Run();
        dmxnode_node.Run();
#ifdef NODE_SHOWFILE
        showfile.Run();
#endif // NODE_SHOWFILE
        pixeltest_pattern.Run();
        board::Run();
    }
}
