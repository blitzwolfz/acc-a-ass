#pragma once

namespace Settings
{
    void Load(const std::filesystem::path& file);
    void Save(); // any thread
    void ResetToDefaults();

    void MarkDirty();
    void SaveIfDirty();
}
