#pragma once

using VitaSettingsPanelClosed = void (*)();

void VitaSettingsPanel_Open(VitaSettingsPanelClosed onClosed);
void VitaSettingsPanel_Close();
bool VitaSettingsPanel_IsOpen();
void VitaSettingsPanel_Render();
