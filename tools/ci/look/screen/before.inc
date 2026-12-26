void MCGContextDrawPlatformText(MCGContextRef self, const unichar_t *p_text, uindex_t p_length, MCGPoint p_location, const MCGFont &p_font, bool p_rtl)
{
	if (!MCGContextIsValid(self))
		return;

	// The transform that drawing will be using
	MCGAffineTransform t_transform = MCGContextGetDeviceTransform(self);

	// Create a text format object describing the font
	IDWriteTextFormat* t_format = MCGDWTextFormatFromHFONT(static_cast<HFONT>(p_font.fid), p_font.size);
	if (t_format == nil)
		return;

	// Create a text layout for the string and this font
	bool t_success = false;
	IDWriteTextLayout* t_layout = nil;
	if (SUCCEEDED(s_DWFactory->CreateTextLayout(p_text, p_length / sizeof(unichar_t), t_format, INFINITY, INFINITY, &t_layout)))
	{
		MCGFloat t_advance = 0.0f;
		MCGFloat t_advance_direction = 1.0f;

		// If the text is RTL, the advance starts from the end and decreases
		if (p_rtl)
		{
			DWRITE_TEXT_METRICS t_metrics;
			t_layout->GetMetrics(&t_metrics);
			t_advance = t_metrics.width;
			t_advance_direction = -1.0f;
		}
		
        // Setup the paint
        SkPaint t_paint;
        if (MCGContextSetupFill(self, t_paint))
        {
            // Drawing callback
            auto t_callback = [=, &t_advance, &t_paint](FLOAT p_x, FLOAT p_y, DWRITE_MEASURING_MODE p_mode, const DWRITE_GLYPH_RUN* p_run, const DWRITE_GLYPH_RUN_DESCRIPTION* p_description)
            {
                // Apply the font face to the Skia paint object
                MCGSkPaintFromDWFontFace(p_run->fontFace, p_run->fontEmSize, t_transform, t_paint);

                // disable LCD rendering when backing layer may be transparent
                if (!MCGContextIsLayerOpaque(self))
                    t_paint.setLCDRenderText(false);

                // Force anti-aliasing on so that we get nicely-rendered text
                t_paint.setAntiAlias(true);

                // Text will be specified by glyph index, not codepoint/codeunit
                t_paint.setTextEncoding(SkPaint::kGlyphID_TextEncoding);

                // Loop over the glyphs in the run
                for (UINT32 i = 0; i < p_run->glyphCount; i++)
                {
                    if (p_rtl)
                    {
                        // Advance the position for the next glyph
                        t_advance += t_advance_direction * p_run->glyphAdvances[i];
                    }
                    
                    // Position for this glyph
                    MCGFloat t_x = p_location.x + t_advance;
                    MCGFloat t_y = p_location.y;
                    if (p_run->glyphOffsets)
                    {
                        t_x += t_advance_direction * p_run->glyphOffsets[i].advanceOffset;
                        t_y += p_run->glyphOffsets[i].ascenderOffset;
                    }

                    if (!p_rtl)
                    {
                        // Advance the position for the next glyph
                        t_advance += t_advance_direction * p_run->glyphAdvances[i];
                    }

                    // Render this glyph to the canvas
                    // Relies on DirectWrite and Skia both using 16-bit integers for glyph indices
                    self->layer->canvas->drawText(&p_run->glyphIndices[i], sizeof(SkGlyphID), t_x, t_y, t_paint);
                }
            };
            
            // Create an object to receive the "Draw" callbacks
            auto* t_renderer = new MCGDWRenderer<decltype(t_callback)>(t_callback);

            // Perform the drawing
            t_layout->Draw(self, t_renderer, 0.0f, 0.0f);

            // Free the renderer object
            t_renderer->Release();
        }
	}

	// Free the DirectWrite objects
	if (t_layout != nil)
		t_layout->Release();
	if (t_format != nil)
		t_format->Release();
}
