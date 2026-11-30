#pragma once

#include <Effects.h>
#include <memory>
#include <string>
#include "EditorContext.h"
#include "EditorCameraController.h"

class EditorObjectManager
{
public:
    void Initialize(ID3D11Device* device);

    bool LoadFromJson(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                      const std::string& filePath);
    void SaveToJson(const EditorState& state, const std::string& filePath) const;
    void HandleFileDropped(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                           const std::wstring& fullPath);

    void UpdateSelectionAndShortcuts(EditorState& state, float viewWidth, float viewHeight);

    void CopySelected(const EditorState& state);
    void Paste(EditorState& state);
    void Duplicate(EditorState& state, int index);
    bool HasClipboard() const
    {
        return m_hasClipboard;
    }

private:
    static bool RayIntersectsAABB(const DirectX::SimpleMath::Vector3& rayOrigin,
                                  const DirectX::SimpleMath::Vector3& rayDir,
                                  const DirectX::SimpleMath::Vector3& boxMin,
                                  const DirectX::SimpleMath::Vector3& boxMax, float& outT);

    std::unique_ptr<DirectX::EffectFactory> m_fxFactory;
    PlacedObject m_clipboardObject;
    bool m_hasClipboard = false;
};