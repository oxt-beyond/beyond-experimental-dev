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

		// If the text is RTL, the advance starts from the end and decreases
		if (p_rtl)
		{
			DWRITE_TEXT_METRICS t_metrics;
			t_layout->GetMetrics(&t_metrics);
			t_advance = t_metrics.width;

			// OXT-Beyond: DirectWrite has to know that too. It decides which
			// way a number, a space or a bracket in the text goes, and where.
			t_layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
			t_layout->SetMaxWidth(t_metrics.width);
			t_layout->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
		}

		// OXT-Beyond: whether a part of the text goes the other way. Where none
		// does, each run is drawn where the last one has ended, as always. (That
		// leaves out the room that DirectWrite gives a tab.)
		bool t_both_ways = false;
		UINT32 t_cluster_count = 0;
		MCAutoArray<DWRITE_CLUSTER_METRICS> t_clusters;
		t_layout->GetClusterMetrics(nullptr, 0, &t_cluster_count);
		if (t_clusters.New(t_cluster_count) && SUCCEEDED(t_layout->GetClusterMetrics(t_clusters.Ptr(), t_cluster_count, &t_cluster_count)))
			for (UINT32 i = 0; i < t_cluster_count && !t_both_ways; i++)
				t_both_ways = (t_clusters[i].isRightToLeft != 0) != p_rtl;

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

                // OXT-Beyond: each run goes in a direction of its own, which can
                // be the other one: a number in a text from right to left does,
                // or a Hebrew word in an English text. All runs went in the
                // text's direction, and such a one was drawn back to front.
                bool t_run_rtl = (p_run->bidiLevel & 1) != 0;
                MCGFloat t_run_direction = t_run_rtl ? -1.0f : 1.0f;

                // It starts at p_x, the end from which it goes.
                if (t_both_ways)
                    t_advance = p_x;

                // OXT-Beyond: a glyph that goes to the left has its right end where
                // the run has come to, by its width in the font. A mark can have
                // one, though it takes no room in the text.
                MCAutoArray<DWRITE_GLYPH_METRICS> t_widths;
                DWRITE_FONT_METRICS t_font_metrics;
                if (t_run_rtl)
                {
                    p_run->fontFace->GetMetrics(&t_font_metrics);
                    if (t_widths.New(p_run->glyphCount) &&
                        FAILED(p_run->fontFace->GetDesignGlyphMetrics(p_run->glyphIndices, p_run->glyphCount, t_widths.Ptr(), p_run->isSideways)))
                        t_widths.Delete();
                }

                // Loop over the glyphs in the run
                for (UINT32 i = 0; i < p_run->glyphCount; i++)
                {
                    MCGFloat t_beyond_advance = 0.0f;
                    if (t_run_rtl)
                    {
                        // Advance the position for the next glyph
                        t_advance += t_run_direction * p_run->glyphAdvances[i];

                        if (i < t_widths.Size())
                            t_beyond_advance = t_widths[i].advanceWidth * p_run->fontEmSize / t_font_metrics.designUnitsPerEm - p_run->glyphAdvances[i];
                        if (fabsf(t_beyond_advance) <= 0.01f)
                            t_beyond_advance = 0.0f;
                    }
                    
                    // Position for this glyph
                    MCGFloat t_x = p_location.x + t_advance - t_beyond_advance;
                    MCGFloat t_y = p_location.y;
                    if (p_run->glyphOffsets)
                    {
                        // OXT-Beyond: upwards, which is to a smaller y. A mark
                        // above or below its letter was moved the other way.
                        t_x += t_run_direction * p_run->glyphOffsets[i].advanceOffset;
                        t_y -= p_run->glyphOffsets[i].ascenderOffset;
                    }

                    if (!t_run_rtl)
                    {
                        // Advance the position for the next glyph
                        t_advance += t_run_direction * p_run->glyphAdvances[i];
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
