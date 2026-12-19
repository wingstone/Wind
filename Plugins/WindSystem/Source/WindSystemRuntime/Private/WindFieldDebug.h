#pragma once

#if WITH_EDITOR
#include "Editor.h"
#include "EditorViewportClient.h"
#include "Engine/World.h"

namespace WindFieldDebug
{
	inline bool ShouldDraw(const UWorld* World)
	{
		if (!World || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::EditorPreview))
		{
			return false;
		}

		// DrawDebug lines are shared by all viewports rendering this world.
		if (GEditor)
		{
			for (const FEditorViewportClient* Client : GEditor->GetAllViewportClients())
			{
				if (Client && Client->IsInGameView() && Client->GetWorld() == World)
				{
					return false;
				}
			}
		}
		return true;
	}
}
#endif
