/* JSRF Decompilation: JSRF/Graffiti/GraffitiMenuPictures.cpp
Object 0x00120420-0x0012223F: the members of CGraffitiMenu (the class of the
object eACTID_GRAFFITIMENU, constructor 0x00127590) that set up and draw its off-screen texture
quads, then the small action CGraffitiTagBoard (vtable 0x001D9118): its constructor and destructor,
which prepare and release them on the menu, DrawStateHint, the scalar deleting destructor
0x00121960 (generated), Exec0Default and DrawListDefault (the steps of the tag board).

*/

#include "GraffitiMenuPictures.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"
#include "../Files/Language.hpp"


// Address: 0x00120420
// Status: matching
// Makes the two textures (0x400 key each) and the two quad buffers that the menu draws into.
void CGraffitiMenu::CreateTextures() {
	this->textKey_MAYBE = g_textureSlots.CreateRenderTargetKey(0x400);
	g_pMGameGLInterface->CreateSurface(0, 0, g_textureSlots.getTexIndex(this->textKey_MAYBE), 2, (CSurface **)&this->surfaceD);
	this->surfaceD->Fill(0);
	this->pictureKey_MAYBE = g_textureSlots.CreateDepthBufferKey_MAYBE(0x400);
	g_pMGameGLInterface->CreateSurface(0, 0, g_textureSlots.getTexIndex(this->pictureKey_MAYBE), 2, (CSurface **)&this->surfaceE);
	this->surfaceE->Fill(0xFF000000);
	if (g_drawFactory->createChild(1, 0, &g_extraQuad_MAYBE) < 0) {
		g_extraQuad_MAYBE = NULL;
		return;
	}
	if (g_drawFactory->createChild(1, 0, &g_textQuad) < 0) {
		g_textQuad = NULL;
	}
}

// Address: 0x00120510
// Status: matching
// Frees the two textures and releases the two quad buffers.
void CGraffitiMenu::FreeTextures() {
	if (this->pictureKey_MAYBE != 0xFFFFFFFF) {
		g_textureSlots.ReleaseTexture(this->pictureKey_MAYBE);
		operator delete(this->surfaceE);
		this->pictureKey_MAYBE = 0xFFFFFFFF;
	}
	if (this->textKey_MAYBE != 0xFFFFFFFF) {
		g_textureSlots.ReleaseTexture(this->textKey_MAYBE);
		operator delete(this->surfaceD);
		this->textKey_MAYBE = 0xFFFFFFFF;
	}
	if (g_extraQuad_MAYBE != NULL) {
		g_extraQuad_MAYBE->Release();
		g_extraQuad_MAYBE = NULL;
	}
	if (g_textQuad != NULL) {
		g_textQuad->Release();
		g_textQuad = NULL;
	}
}

// Address: 0x001205A0
// Status: matching
// Makes the five quad buffers of the row.
void CGraffitiMenu::CreateRowQuads() {
	for (int i = 0; i < 5; i++) {
		if (g_drawFactory->createChild(1, 0, &g_rowQuads[i]) < 0) {
			g_rowQuads[i] = NULL;
		}
	}
}

// Address: 0x001205D0
// Status: matching
// Releases the five quad buffers of the row.
void CGraffitiMenu::ReleaseRowQuads() {
	for (int i = 0; i < 5; i++) {
		if (g_rowQuads[i] != NULL) {
			g_rowQuads[i]->Release();
			g_rowQuads[i] = NULL;
		}
	}
}

// Address: 0x00120600
// Status: matching
// Keeps a copy of the pixels of surfaceC (as many as the picture of this size has) in a new buffer.
void CGraffitiMenu::SavePixels(int index) {
	g_savedPixels = (DWORD *)operator new(0x100000);
	DWORD * pixels;
	this->surfaceA->Lock((void **)&pixels, 0, 0);
	DWORD * src = pixels;
	for (UINT i = 0; i < g_picturePixelCounts[index]; i++) {
		g_savedPixels[i] = src[i];
	}
	this->surfaceA->Unlock();
}

// Address: 0x00120670
// Status: matching
// The locked pixels are declared at the top of the function (in the block, VC7 puts them in the dead slot of
// index) and read through a local copy.
// Draws the picture of this size index into its render target (grey background, the row of five quads) and
// keeps two reduced copies of the pixels of surfaceD: one every step pixels (at most 0x1000 of them) and one
// of every pixel (at most 0x40000).
void CGraffitiMenu::CapturePicture(int index) {
	WORD * pixels;
	if (g_alphaBlendEnabled != 1) {
		g_alphaBlendEnabled = 1;
		g_pMGameGLInterface->setAlphaBlendEnabled(1);
	}
	if (g_lighting != 1) {
		g_lighting = 1;
		g_pMGameGLInterface->setLighting(1);
	}
	if (g_pMGameGLInterface->setRenderTargetFromArray(g_textureSlots.getTexIndex(this->keyB)) >= 0) {
		D3DRECT rect;
		rect.x1 = 0;
		rect.y1 = 0;
		rect.x2 = g_renderSizes[index].w;
		rect.y2 = g_renderSizes[index].h;
		g_pMGameGLInterface->setViewport(&rect);
		g_pMGameGLInterface->setClearColour(0xC0C0C0);
		g_pMGameGLInterface->clear(0xFFFFFFFF);
		rect.x2 = g_renderSizes[index].w - 1;
		rect.y2 = g_renderSizes[index].h - 1;
		rect.x1 = 1;
		rect.y1 = 1;
		g_pMGameGLInterface->setViewport(&rect);
		if (g_pMGameGLInterface->return0() >= 0) {
			if (g_textureOps[0] != 2) {
				g_textureOps[0] = 2;
				g_pMGameGLInterface->setTextureOps(0, 2);
			}
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
			g_pMGameGLInterface->SetAddressMode(0, 0);
			this->DrawEditorPicture();
			if (g_texIndexPerStage[0] != -1) {
				g_texIndexPerStage[0] = -1;
				g_pMGameGLInterface->setTextureByIndex(0, -1);
			}
			g_pMGameGLInterface->SetAddressMode(0, 1);
			this->DrawLayer();
			g_pMGameGLInterface->setRenderTargetFromArray(-1);
			g_pMGameGLInterface->setViewport(NULL);
			g_pMGameGLInterface->ReturnZeroAlt();
		}
		g_savedPalette = (WORD *)operator new(0x2000);
		g_savedPicture = (WORD *)operator new(0x80000);
		this->surfaceB->Lock((void **)&pixels, 0, 0);
		WORD * src = pixels;
		UINT n = 0;
		for (UINT y = 0; y < g_pictureSampling[index].rows; y += g_pictureSampling[index].step) {
			for (UINT x = 0; x < g_pictureSampling[index].cols; x += g_pictureSampling[index].step) {
				if (n >= 0x1000) {
					break;
				}
				g_savedPalette[n] = src[g_pictureSampling[index].pitch * y + x];
				n++;
			}
		}
		n = 0;
		for (UINT y = 0; y < g_pictureSampling[index].rows; y++) {
			for (UINT x = 0; x < g_pictureSampling[index].cols; x++) {
				if (n >= 0x40000) {
					break;
				}
				g_savedPicture[n] = src[g_pictureSampling[index].pitch * y + x];
				n++;
			}
		}
		this->surfaceB->Unlock();
	}
}

// Address: 0x00120960
// Status: matching
// Puts the copy of the pixels back into surfaceC and frees the three buffers.
void CGraffitiMenu::RestorePixels(int index) {
	DWORD * pixels;
	this->surfaceA->Lock((void **)&pixels, 0, 0);
	DWORD * dst = pixels;
	for (UINT i = 0; i < g_picturePixelCounts[index]; i++) {
		dst[i] = g_savedPixels[i];
	}
	this->surfaceA->Unlock();
	operator delete(g_savedPixels);
	operator delete(g_savedPalette);
	operator delete(g_savedPicture);
}

// Address: 0x001209E0
// Status: matching
// Draws the entries of the list of this size index, rotated by the record of the index.
void CGraffitiMenu::DrawListEntries(int index) {
	PushIdentityMatrix();
	RotateZ((int)((float)this->layerPens[index].angleZ * 182.04444885253906f));
	GraffitiPart * entry = this->layers[index];
	for (int i = 15; i != 0; i--) {
		if (entry->id >= 0) {
			PushMatrix();
			this->DrawPart(entry, &this->layerPens[index]);
			g_pMGameGLInterface->SetProjection(0x18E3, 1.0f, 20000.0f);
			PopMatrix();
		}
		entry++;
	}
	PopMatrix();
}

// Address: 0x00120A80
// Status: matching
// The x87 work follows the expression shapes: the second vertex computes its scaled width and reads its
// top into locals first, the third multiplies scale by the height, and the fourth adds x before the
// scaled width; the one-line forms schedule six instructions differently (the integer copies of u and v
// against the floating point work of the second vertex).
// Draws the quad of the row of this size index, in the colour, with the texture keyB.
void CGraffitiMenu::DrawRowQuad(int index, D3DCOLOR colour) {
	float u = g_picturePositions[index].x;
	CQuadBatch * quads = g_rowQuads[index];
	float v = g_picturePositions[index].y;
	if (quads->BeginBatch() >= 0) {
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->pictureKey_MAYBE)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->pictureKey_MAYBE);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->pictureKey_MAYBE));
		}
		g_rowVertices[0].x = g_rowPlaces[index].x;
		g_rowVertices[0].y = g_rowPlaces[index].y;
		g_rowVertices[0].colour = colour;
		g_rowVertices[0].specular_MAYBE = 0;
		g_rowVertices[0].u = u;
		g_rowVertices[0].v = v;
		float width = (float)g_tagPictureSizes[index].w * g_rowPlaces[index].scale;
		g_rowVertices[1].x = width + g_rowPlaces[index].x;
		float top = g_rowPlaces[index].y;
		g_rowVertices[1].y = top;
		g_rowVertices[1].colour = colour;
		g_rowVertices[1].specular_MAYBE = 0;
		g_rowVertices[1].u = (float)g_tagPictureSizes[index].w + u;
		g_rowVertices[1].v = v;
		g_rowVertices[2].x = g_rowPlaces[index].x;
		g_rowVertices[2].y = (float)(g_rowPlaces[index].scale * (float)g_tagPictureSizes[index].h) + g_rowPlaces[index].y;
		g_rowVertices[2].colour = colour;
		g_rowVertices[2].specular_MAYBE = 0;
		g_rowVertices[2].u = u;
		g_rowVertices[2].v = v + (float)g_tagPictureSizes[index].h;
		g_rowVertices[3].x = g_rowPlaces[index].x + ((float)g_tagPictureSizes[index].w * g_rowPlaces[index].scale);
		float height = (float)g_tagPictureSizes[index].h * g_rowPlaces[index].scale;
		g_rowVertices[3].y = height + g_rowPlaces[index].y;
		g_rowVertices[3].colour = colour;
		g_rowVertices[3].specular_MAYBE = 0;
		g_rowVertices[3].u = (float)g_tagPictureSizes[index].w + u;
		g_rowVertices[3].v = (float)g_tagPictureSizes[index].h + v;
		g_rowQuads[index]->WriteQuad(g_rowVertices, 0);
		g_rowQuads[index]->EndBatch();
		g_rowQuads[index]->SetScale(2.0f, -0.1f);
		g_rowQuads[index]->DrawQuads(1);
	}
}

// Address: 0x00120C70
// Status: matching
// A plain loop over the row: VC7 unrolls it by four. The two parts of the position are locals, which fixes the
// order of the x87 add.
// Copies the picture of the file (the pixels start 0x12 bytes in, rows from the last to the first) into
// surfaceA at the position of the size index; four pixels at a time, then the rest of the row.
void CGraffitiMenu::CopyFilePicture(int index) {
	DWORD ** file = (DWORD **)FileGet(eFILETYPE_MARKTEX, 0, 0, 0);
	if (file != NULL) {
		DWORD * pixels;
		this->surfaceD->Lock((void **)&pixels, 0, 0);
		DWORD * dst = pixels;
		int last = g_filePictureSizes[index].w - 1;
		DWORD * src = (DWORD *)((BYTE *)*file + 0x12);
		int row = g_filePictureSizes[index].h - 1;
		int k = 0;
		for (; row >= 0; k++, row--) {
			for (int x = 0; x <= last; x++) {
				float fy = ((float)k + g_picturePositions[index].y) * 1024.0f;
				float fx = (float)x + g_picturePositions[index].x;
				dst[(int)(fy + fx)] = src[g_filePictureSizes[index].w * row + x];
			}
		}
		this->surfaceD->Unlock();
		FileFree(eFILETYPE_MARKTEX, 0);
	}
}

// Address: 0x00120EA0
// Status: matching
// The second index is load-bearing: `p[i + 0x80000]` makes the compiler walk a byte offset, and a copy through one local
// pointer becomes a rep movsd.
// Copies the first 0x80000 pixels of surfaceA to the 0x80000 after them (the parameter is not used).
void CGraffitiMenu::CopyPixelsToSecondHalf(int index_MAYBE) {
	DWORD * pixels;
	this->surfaceD->Lock((void **)&pixels, 0, 0);
	DWORD * p = pixels;
	UINT i = 0;
	UINT j = 0x80000;
	while (i < 0x80000) {
		p[j] = p[i];
		i++;
		j++;
	}
	this->surfaceD->Unlock();
}

// Address: 0x00120EF0
// Status: matching
// The reverse of 0x00120EA0 (the parameter is not used).
void CGraffitiMenu::CopyPixelsFromSecondHalf(int index_MAYBE) {
	DWORD * pixels;
	this->surfaceD->Lock((void **)&pixels, 0, 0);
	DWORD * p = pixels;
	UINT i = 0;
	UINT j = 0x80000;
	while (i < 0x80000) {
		p[i] = p[j];
		i++;
		j++;
	}
	this->surfaceD->Unlock();
}

// Address: 0x00120F40
// Status: matching
// Draws the quad of the text of this size index with the texture keyA, white (the other parameters are not used).
void CGraffitiMenu::DrawTextQuad(int index, int textIndex_MAYBE, int flags_MAYBE) {
	if (g_textQuad->BeginBatch() >= 0) {
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->textKey_MAYBE)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->textKey_MAYBE);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->textKey_MAYBE));
		}
		float x = g_picturePositions[index].x;
		float y = g_picturePositions[index].y;
		g_textVertices[0].x = x;
		g_textVertices[0].y = y;
		g_textVertices[0].colour = 0xFFFFFFFF;
		g_textVertices[0].specular_MAYBE = 0;
		g_textVertices[0].u = x;
		g_textVertices[0].v = y;
		g_textVertices[1].x = x + g_textQuadWidths[index];
		g_textVertices[1].y = y;
		g_textVertices[1].colour = 0xFFFFFFFF;
		g_textVertices[1].specular_MAYBE = 0;
		g_textVertices[1].u = x + g_textQuadTexWidths[index];
		g_textVertices[1].v = y;
		g_textVertices[2].x = x;
		g_textVertices[2].y = y + g_textQuadHeights[index];
		g_textVertices[2].colour = 0xFFFFFFFF;
		g_textVertices[2].specular_MAYBE = 0;
		g_textVertices[2].u = x;
		g_textVertices[2].v = y + g_textQuadTexHeights[index];
		g_textVertices[3].x = x + g_textQuadWidths[index];
		g_textVertices[3].y = y + g_textQuadHeights[index];
		g_textVertices[3].colour = 0xFFFFFFFF;
		g_textVertices[3].specular_MAYBE = 0;
		g_textVertices[3].u = x + g_textQuadTexWidths[index];
		g_textVertices[3].v = y + g_textQuadTexHeights[index];
		g_textQuad->SetScale(this->rangeSize_MAYBE + 14900.0f, -0.1f);
		g_textQuad->WriteQuad(g_textVertices, 0);
		g_textQuad->EndBatch();
	}
	g_textQuad->DrawQuads(1);
}

// Address: 0x00121100
// Status: matching
// The same with one parameter.
void CGraffitiMenu::DrawPlainTextQuad(int index) {
	if (g_textQuad->BeginBatch() >= 0) {
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->textKey_MAYBE)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->textKey_MAYBE);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->textKey_MAYBE));
		}
		float x = g_picturePositions[index].x;
		float y = g_picturePositions[index].y;
		g_textVertices[0].x = x;
		g_textVertices[0].y = y;
		g_textVertices[0].colour = 0xFFFFFFFF;
		g_textVertices[0].specular_MAYBE = 0;
		g_textVertices[0].u = x;
		g_textVertices[0].v = y;
		g_textVertices[1].x = x + g_textQuadWidths[index];
		g_textVertices[1].y = y;
		g_textVertices[1].colour = 0xFFFFFFFF;
		g_textVertices[1].specular_MAYBE = 0;
		g_textVertices[1].u = x + g_textQuadTexWidths[index];
		g_textVertices[1].v = y;
		g_textVertices[2].x = x;
		g_textVertices[2].y = y + g_textQuadHeights[index];
		g_textVertices[2].colour = 0xFFFFFFFF;
		g_textVertices[2].specular_MAYBE = 0;
		g_textVertices[2].u = x;
		g_textVertices[2].v = y + g_textQuadTexHeights[index];
		g_textVertices[3].x = x + g_textQuadWidths[index];
		g_textVertices[3].y = y + g_textQuadHeights[index];
		g_textVertices[3].colour = 0xFFFFFFFF;
		g_textVertices[3].specular_MAYBE = 0;
		g_textVertices[3].u = x + g_textQuadTexWidths[index];
		g_textVertices[3].v = y + g_textQuadTexHeights[index];
		g_textQuad->SetScale(this->rangeSize_MAYBE + 14900.0f, -0.1f);
		g_textQuad->WriteQuad(g_textVertices, 0);
		g_textQuad->EndBatch();
	}
	g_textQuad->DrawQuads(1);
}

// Address: 0x001212C0
// Status: matching
// Draws the picture of this size index into the render target keyB: the quad of the text, the row and the
// entries of the list, over a transparent background.
void CGraffitiMenu::RenderPicture(int index) {
	if (g_alphaBlendEnabled != 1) {
		g_alphaBlendEnabled = 1;
		g_pMGameGLInterface->setAlphaBlendEnabled(1);
	}
	if (g_lighting != 1) {
		g_lighting = 1;
		g_pMGameGLInterface->setLighting(1);
	}
	float u = g_picturePositions[index].x;
	float v = g_picturePositions[index].y;
	if (g_pMGameGLInterface->setRenderTargetFromArray(g_textureSlots.getTexIndex(this->pictureKey_MAYBE)) >= 0) {
		D3DRECT rect;
		rect.x1 = (int)u;
		rect.y1 = (int)v;
		rect.x2 = (int)((float)g_tagPictureSizes[index].w + u);
		rect.y2 = (int)((float)g_tagPictureSizes[index].h + v);
		g_pMGameGLInterface->setViewport(&rect);
		if (g_pMGameGLInterface->return0() >= 0) {
			g_pMGameGLInterface->setClearColour(0);
			g_pMGameGLInterface->clear(0xFFFFFFFF);
			if (g_textureOps[0] != 2) {
				g_textureOps[0] = 2;
				g_pMGameGLInterface->setTextureOps(0, 2);
			}
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
			this->DrawSizeQuad(index);
			// port: the picture is drawn over its backing whatever their depths (and in RenderPictureUnlit). The
			// quads' depths come out a few millionths apart, either way round from one frame to another, and while
			// the prompt asks whether a picked graffiti is the one wanted the picture came out behind its backing:
			// the prompt showed the backing alone.
			g_pMGameGLInterface->SetDepthFunc(0x207);
			if (this->tags[0].selected[index] >= 500) {
				this->DrawTextQuad(index, this->tags[0].selected[index] - 500, 0);
			} else {
				this->DrawPlainTextQuad(index);
			}
			g_pMGameGLInterface->SetDepthFunc(0x203);
			this->DrawListEntries(index);
			g_pMGameGLInterface->setViewport(NULL);
			g_pMGameGLInterface->ReturnZeroAlt();
		}
		g_pMGameGLInterface->setRenderTargetFromArray(-1);
	}
}

// Address: 0x00121480
// Status: matching
// The same without the clear colour, with the lighting off.
void CGraffitiMenu::RenderPictureUnlit(int index) {
	if (g_alphaBlendEnabled != 1) {
		g_alphaBlendEnabled = 1;
		g_pMGameGLInterface->setAlphaBlendEnabled(1);
	}
	if (g_lighting != 0) {
		g_lighting = 0;
		g_pMGameGLInterface->setLighting(0);
	}
	float u = g_picturePositions[index].x;
	float v = g_picturePositions[index].y;
	if (g_pMGameGLInterface->setRenderTargetFromArray(g_textureSlots.getTexIndex(this->pictureKey_MAYBE)) >= 0) {
		D3DRECT rect;
		rect.x1 = (int)u;
		rect.y1 = (int)v;
		rect.x2 = (int)((float)g_tagPictureSizes[index].w + u);
		rect.y2 = (int)((float)g_tagPictureSizes[index].h + v);
		g_pMGameGLInterface->setViewport(&rect);
		if (g_pMGameGLInterface->return0() >= 0) {
			g_pMGameGLInterface->clear(0xFFFFFFFF);
			if (g_textureOps[0] != 2) {
				g_textureOps[0] = 2;
				g_pMGameGLInterface->setTextureOps(0, 2);
			}
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
			this->DrawSizeQuad(index);
			// port: as in RenderPicture
			g_pMGameGLInterface->SetDepthFunc(0x207);
			if (this->tags[0].selected[index] >= 500) {
				this->DrawTextQuad(index, this->tags[0].selected[index] - 500, 0);
			} else {
				this->DrawPlainTextQuad(index);
			}
			g_pMGameGLInterface->SetDepthFunc(0x203);
			this->DrawListEntries(index);
			g_pMGameGLInterface->setViewport(NULL);
			g_pMGameGLInterface->ReturnZeroAlt();
		}
		g_pMGameGLInterface->setRenderTargetFromArray(-1);
	}
}

// Address: 0x00121640
// Status: matching
// DrawRowQuad in white, with the alpha of the menu (255 times alpha) when it is below 1.
void CGraffitiMenu::DrawRowQuadWithMenuAlpha(int index) {
	D3DCOLOR colour;
	if (this->alpha >= 1.0f) {
		colour = 0xFFFFFFFF;
	} else {
		colour = ((int)(this->alpha * 255.0f) << 24) | 0xFFFFFF;
	}
	this->DrawRowQuad(index, colour);
}

// Address: 0x001216A0
// Status: matching
// The same with the alpha as a parameter.
void CGraffitiMenu::DrawRowQuadWithAlpha(int index, float alpha) {
	D3DCOLOR colour;
	if (alpha >= 1.0f) {
		colour = 0xFFFFFFFF;
	} else {
		colour = ((int)(alpha * 255.0f) << 24) | 0xFFFFFF;
	}
	this->DrawRowQuad(index, colour);
}

// Address: 0x001216F0
// Status: matching
CGraffitiTagBoard::CGraffitiTagBoard(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	CGraffitiMenu * menu = (CGraffitiMenu *)g_lpActMan->GetAction(eACTID_GRAFFITIMENU);
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x200);
	this->state = 0;
	menu->CreateTextures();
	menu->CreateSizeQuads();
	menu->CreateRowQuads();
	g_lpActMan->SetGlobal((eGLOBAL)0x1C8, 1);
	for (int i = 0; i < 4; i++) {
		this->tags[i].selected[0] = menu->tags[i].selected[0];
		this->tags[i].selected[1] = menu->tags[i].selected[1];
		this->tags[i].selected[2] = menu->tags[i].selected[2];
		this->tags[i].selected[3] = menu->tags[i].selected[3];
		this->tags[i].selected[4] = menu->tags[i].selected[4];
	}
}

// Address: 0x001217D0
// Status: matching
// Not declared in the original: the destructor puts the tags back, then the base destructor.
CGraffitiTagBoard::~CGraffitiTagBoard() {
	CGraffitiMenu * menu = (CGraffitiMenu *)g_lpActMan->GetAction(eACTID_GRAFFITIMENU);
	menu->FreeTextures();
	menu->ReleaseSizeQuads();
	menu->ReleaseRowQuads();
	for (int i = 0; i < 4; i++) {
		menu->tags[i].selected[0] = this->tags[i].selected[0];
		menu->tags[i].selected[1] = this->tags[i].selected[1];
		menu->tags[i].selected[2] = this->tags[i].selected[2];
		menu->tags[i].selected[3] = this->tags[i].selected[3];
		menu->tags[i].selected[4] = this->tags[i].selected[4];
	}
}

// Address: 0x00121880
// Status: matching
// Draws the hint of the state (the first or the second string of the language) at the bottom
// left, in white faded with the alpha of the menu. No function calls it.
void CGraffitiTagBoard::DrawStateHint() {
	CGraffitiMenu * menu = (CGraffitiMenu *)g_lpActMan->GetAction(eACTID_GRAFFITIMENU);
	if (this->state == 0) {
		return;
	}
	D3DCOLOR colour;
	if (menu->alpha >= 1.0f) {
		colour = 0xFFFFFFFF;
	} else {
		colour = ((int)(menu->alpha * 255.0f) << 24) | 0xFFFFFF;
	}
	switch (this->state) {
	case 1:
	case 3:
	case 4:
	case 5:
	case 9:
	case 10:
	case 12:
		drawTextEx(48.0f, 378.0f, 1.0f, colour, 0.8f, 0.8f, g_tagBoardHints[g_Language.Get()][0]);
		break;
	case 8:
		drawTextEx(48.0f, 378.0f, 1.0f, colour, 0.8f, 0.8f, g_tagBoardHints[g_Language.Get()][1]);
		break;
	}
}

// 0x00121960 is the scalar deleting destructor (slot 0), generated with the destructor.

// Address: 0x00121960
// Status: matching
// CGraffitiTagBoard::`scalar_deleting_destructor', generated with the vtable.

extern D3DRECT g_graffitiViewport;
// Address: 0x00225B18
D3DRECT g_graffitiViewport = { 0, 0, 0x280, 0x1e0 };

// Address: 0x00225B28
D3DRECT g_graffitiViewportB_MAYBE = { 0, 0, 0x280, 0x1e0 };

// The widths of the textures of the five sizes; no code reads this copy or the three behind it
// Address: 0x00225B38
UINT g_textureWidthsA_MAYBE[5] = { 0x80, 0x80, 0x200, 0x200, 0x400 };


// Address: 0x00225B4C
GraffitiSize g_tagPictureSizes[5] = {
	{ 0x80, 0x80 },
	{ 0x80, 0x80 },
	{ 0x180, 0x100 },
	{ 0x200, 0x100 },
	{ 0x400, 0x100 }
};

// Address: 0x00225B74
GraffitiPos g_picturePositions[5] = {
	{ 896.0f, 0.0f },
	{ 896.0f, 128.0f },
	{ 512.0f, 0.0f },
	{ 0.0f, 0.0f },
	{ 0.0f, 256.0f }
};

// Address: 0x00225B9C
UINT g_textureWidthsB_MAYBE[5] = { 0x80, 0x80, 0x200, 0x200, 0x400 };

// Address: 0x00225BB0
UINT g_textureWidthsC_MAYBE[5] = { 0x80, 0x80, 0x200, 0x200, 0x400 };


// Address: 0x00225BC4
UINT g_picturePixelCounts[5] = {
	0x4000, 0x4000, 0x20000, 0x20000, 0x40000
};


// Address: 0x00225BD8
GraffitiPixels g_pictureSampling[5] = {
	{ 0x80, 0x80, 0x80, 4 },
	{ 0x80, 0x80, 0x80, 4 },
	{ 0x200, 0x180, 0x100, 8 },
	{ 0x200, 0x200, 0x100, 8 },
	{ 0x400, 0x400, 0x100, 8 }
};

// Address: 0x00225C28
GraffitiSize g_renderSizes[10] = {
	{ 0x80, 0x80 },
	{ 0x80, 0x80 },
	{ 0x180, 0x100 },
	{ 0x200, 0x100 },
	{ 0x400, 0x100 },
	{ 0x20, 0x20 },
	{ 0x20, 0x20 },
	{ 0x30, 0x20 },
	{ 0x40, 0x20 },
	{ 0x80, 0x20 }
};

// Address: 0x00225C78
int g_spareIndex_MAYBE = -1;

// Address: 0x00225C7C
GraffitiPlace g_rowPlaces[5] = {
	{ 256.0f, 40.0f, 1.0f },
	{ 256.0f, 40.0f, 1.0f },
	{ 224.0f, 40.0f, 0.5f },
	{ 192.0f, 40.0f, 0.5f },
	{ 64.0f, 40.0f, 0.5f }
};


// Address: 0x00225CB8
float g_textQuadWidths[5] = { 128.0f, 128.0f, 384.0f, 512.0f, 1024.0f };

// Address: 0x00225CCC
float g_textQuadHeights[5] = { 128.0f, 128.0f, 256.0f, 256.0f, 256.0f };

// Address: 0x00225CE0
float g_textQuadTexWidths[5] = { 128.0f, 128.0f, 384.0f, 512.0f, 1024.0f };

// Address: 0x00225CF4
float g_textQuadTexHeights[5] = { 128.0f, 128.0f, 256.0f, 256.0f, 256.0f };

// Two more copies of the widths and heights of the text quads, which no code reads
// Address: 0x00225D08
float g_textQuadWidthsB_MAYBE[5] = { 128.0f, 128.0f, 384.0f, 512.0f, 1024.0f };

// Address: 0x00225D1C
float g_textQuadHeightsB_MAYBE[5] = { 128.0f, 128.0f, 256.0f, 256.0f, 256.0f };

// Address: 0x00225D30
float g_textQuadWidthsC_MAYBE[5] = { 128.0f, 128.0f, 384.0f, 512.0f, 1024.0f };

// Address: 0x00225D44
float g_textQuadHeightsC_MAYBE[5] = { 128.0f, 128.0f, 256.0f, 256.0f, 256.0f };

// The rectangles of the five pictures in the texture (left, top, right, bottom), which no code reads
// Address: 0x00225D58
float g_pictureRects_MAYBE[5][4] = {
	{ 896.0f, 0.0f, 1024.0f, 128.0f },
	{ 896.0f, 128.0f, 1024.0f, 256.0f },
	{ 512.0f, 0.0f, 896.0f, 256.0f },
	{ 0.0f, 0.0f, 512.0f, 256.0f },
	{ 0.0f, 256.0f, 1024.0f, 256.0f }
};

// Address: 0x00225DA8
GraffitiSize g_filePictureSizes[5] = {
	{ 0x80, 0x80 },
	{ 0x80, 0x80 },
	{ 0x180, 0x100 },
	{ 0x200, 0x100 },
	{ 0x400, 0x100 }
};

// Address: 0x00225DD0
UINT g_textureWidthsD_MAYBE[5] = { 0x80, 0x80, 0x200, 0x200, 0x400 };

// Address: 0x00225DE4
int g_spareIndexB_MAYBE = -1;


extern char * g_tagBoardHintsJapanese[2];

extern char * g_tagBoardHintsEnglish[2];

extern char * g_tagBoardHintsFrench[2];

extern char * g_tagBoardHintsGerman[2];

extern char * g_tagBoardHintsSpanish[2];

extern char * g_tagBoardHintsItalian[2];

extern char ** g_tagBoardHints[6];

// Address: 0x00258B00
GraffitiVertex g_rowVertices[8] = { 0 };


// Address: 0x00258BC0
CQuadBatch * g_rowQuads[5] = { 0 };

// Address: 0x00258BD4
// Layout: stand-in (bytes no code reads, named for the gap they fill)
BYTE g_quadPadding_MAYBE[0x34] = { 0 };


// Address: 0x00258C08
GraffitiVertex g_textVertices[4] = { 0 };

// Address: 0x00258C68
CQuadBatch * g_extraQuad_MAYBE = 0;

// Address: 0x00258C6C
CQuadBatch * g_textQuad = 0;

// Address: 0x00258C70
DWORD * g_savedPixels = 0;

// Address: 0x00258C74
WORD * g_savedPalette = 0;

// Address: 0x00258C78
WORD * g_savedPicture = 0;

// Address: 0x00258C7C
// Layout: stand-in (12 bytes of the original's .bss that no code reads, between the buffers above and
// GraffitiTagEdit's first table; whose they are is not known)
DWORD g_spareBss_MAYBE[3] = { 0 };
