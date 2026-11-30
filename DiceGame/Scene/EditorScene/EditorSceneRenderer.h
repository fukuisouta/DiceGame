#pragma once

#include <Effects.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <wrl/client.h>
#include <unordered_map>
#include <memory>
#include <string>
#include "GameContext.h"
#include "GridField.h"
#include "DiceBattleGame.h"
#include "EditorContext.h"
#include "EditorCameraController.h"

class EditorSceneRenderer
{
public:
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
    void UpdatePreviewInteraction(EditorState& state, float viewWidth, float viewHeight);
    void RenderViewport(GameContext& gameContext, EditorState& state, const EditorCameraController& camera,
                        GridField& field, DiceBattleGame& gameLogic, float viewWidth, float viewHeight, float workPosY);

private:
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> GetOrLoadTexture(ID3D11Device* device, const std::string& texName);
    void DrawQuad();

    std::unique_ptr<DirectX::BasicEffect> m_effect;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionNormalTexture>> m_primitiveBatch;
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> m_textureCache;

    RECT m_startBtnRect = {0, 0, 0, 0};
    RECT m_exitBtnRect = {0, 0, 0, 0};
};