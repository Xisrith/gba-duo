package com.xisrith.duoboy;

import android.content.Context;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.TextUtils;
import android.util.DisplayMetrics;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.time.ZoneId;
import java.util.Locale;

/**
 * Centered dark pause card over a dimmed backdrop on the top screen (pure Android Views, zero AndroidX).
 */
final class PauseMenuView extends FrameLayout {
    private static final int BACKDROP_COLOR = 0xB8000000;
    private static final int CARD_FILL = 0xF2181C24;
    private static final int CARD_BORDER = 0x2EFFFFFF;
    private static final int DIVIDER_COLOR = 0x20FFFFFF;

    private static final int EYEBROW_COLOR = 0xFF8FA3BF;
    private static final int TITLE_COLOR = 0xFFF5F7FA;

    private static final int ROW_ACTIVE_FILL = 0x3A5B8DEF;
    private static final int ROW_ACTIVE_BORDER = 0xA673A5FF;
    private static final int ROW_QUIT_ACTIVE_FILL = 0x36E05A5A;
    private static final int ROW_QUIT_ACTIVE_BORDER = 0x99F07070;
    private static final int ROW_DISABLED_ACTIVE_FILL = 0x1EFFFFFF;
    private static final int ROW_DISABLED_ACTIVE_BORDER = 0x4DFFFFFF;

    private static final int TEXT_ACTIVE = 0xFFFFFFFF;
    private static final int TEXT_QUIT_ACTIVE = 0xFFFFE2E2;
    private static final int TEXT_INACTIVE = 0xFFD5DCE6;
    private static final int TEXT_DISABLED_ACTIVE = 0xFF8B94A3;
    private static final int TEXT_DISABLED = 0xFF5C6573;

    private static final int DETAIL_ACTIVE = 0xFFD8E6FF;
    private static final int DETAIL_INACTIVE = 0xFF8D98AA;
    private static final int DETAIL_DISABLED_ACTIVE = 0xFF6F7887;
    private static final int DETAIL_DISABLED = 0xFF4E5663;

    private static final int SPEED_PILL_ACTIVE = 0x33FFFFFF;
    private static final int SPEED_PILL_INACTIVE = 0x1AFFFFFF;

    private static final int HINT_COLOR = 0xFF737E91;
    private static final int STATUS_SUCCESS_FILL = 0x262ECC71;
    private static final int STATUS_SUCCESS_BORDER = 0x702ECC71;
    private static final int STATUS_SUCCESS_TEXT = 0xFFA2F2C1;
    private static final int STATUS_INFO_FILL = 0x265B8DEF;
    private static final int STATUS_INFO_BORDER = 0x705B8DEF;
    private static final int STATUS_INFO_TEXT = 0xFFBBD6FF;
    private static final int STATUS_ERROR_FILL = 0x28E05A5A;
    private static final int STATUS_ERROR_BORDER = 0x78E05A5A;
    private static final int STATUS_ERROR_TEXT = 0xFFFFBABA;

    private static final String IDLE_HINT = "D-pad Navigate  \u00B7  A Select  \u00B7  B Resume";

    private final float density;
    private final LinearLayout[] rowViews;
    private final TextView[] rowLabels;
    private final TextView[] rowDetails;
    private final GradientDrawable[] rowBackgrounds;
    private final GradientDrawable speedBadgeBackground;
    private final TextView statusBanner;
    private final GradientDrawable statusBackground;

    PauseMenuView(Context context, String gameTitle) {
        super(context);
        DisplayMetrics dm = context.getResources().getDisplayMetrics();
        this.density = dm.density;

        setBackgroundColor(BACKDROP_COLOR);
        setVisibility(View.GONE);

        int cardWidth = Math.min(dp(420), (int) (dm.widthPixels * 0.84f));
        LinearLayout card = new LinearLayout(context);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setBackground(roundedRect(CARD_FILL, CARD_BORDER, dp(1), dp(16)));
        card.setElevation(dp(12));
        card.setPadding(dp(22), dp(18), dp(22), dp(16));

        TextView eyebrow = new TextView(context);
        eyebrow.setText("PAUSED");
        eyebrow.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
        eyebrow.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
        eyebrow.setLetterSpacing(0.14f);
        eyebrow.setTextColor(EYEBROW_COLOR);
        card.addView(eyebrow);

        TextView title = new TextView(context);
        title.setText(gameTitle);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 19);
        title.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
        title.setTextColor(TITLE_COLOR);
        title.setMaxLines(1);
        title.setEllipsize(TextUtils.TruncateAt.END);
        LinearLayout.LayoutParams titleParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        titleParams.topMargin = dp(2);
        card.addView(title, titleParams);

        View divider = new View(context);
        divider.setBackgroundColor(DIVIDER_COLOR);
        LinearLayout.LayoutParams dividerParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, Math.max(1, dp(1)));
        dividerParams.topMargin = dp(12);
        dividerParams.bottomMargin = dp(8);
        card.addView(divider, dividerParams);

        PauseMenuModel.Action[] actions = PauseMenuModel.Action.values();
        rowViews = new LinearLayout[actions.length];
        rowLabels = new TextView[actions.length];
        rowDetails = new TextView[actions.length];
        rowBackgrounds = new GradientDrawable[actions.length];
        speedBadgeBackground = roundedRect(SPEED_PILL_INACTIVE, 0, 0, dp(6));

        for (int i = 0; i < actions.length; i++) {
            PauseMenuModel.Action action = actions[i];
            LinearLayout row = new LinearLayout(context);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setGravity(Gravity.CENTER_VERTICAL);
            row.setPadding(dp(14), dp(10), dp(14), dp(10));

            GradientDrawable bg = roundedRect(0, 0, 0, dp(10));
            row.setBackground(bg);

            TextView label = new TextView(context);
            label.setText(action.label);
            label.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
            label.setTypeface(Typeface.SANS_SERIF);
            label.setMaxLines(1);
            label.setEllipsize(TextUtils.TruncateAt.END);
            LinearLayout.LayoutParams labelParams = new LinearLayout.LayoutParams(
                    0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            row.addView(label, labelParams);

            TextView detail = new TextView(context);
            detail.setMaxLines(1);
            detail.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
            LinearLayout.LayoutParams detailParams = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            detailParams.leftMargin = dp(12);
            if (action == PauseMenuModel.Action.FAST_FORWARD) {
                detail.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
                detail.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
                detail.setPadding(dp(10), dp(3), dp(10), dp(3));
                detail.setBackground(speedBadgeBackground);
            } else if (action == PauseMenuModel.Action.LOAD_STATE) {
                detail.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
                detail.setTypeface(Typeface.SANS_SERIF);
            } else {
                detail.setVisibility(View.GONE);
            }
            row.addView(detail, detailParams);

            LinearLayout.LayoutParams rowParams = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            rowParams.topMargin = dp(2);
            rowParams.bottomMargin = dp(2);
            card.addView(row, rowParams);

            rowViews[i] = row;
            rowLabels[i] = label;
            rowDetails[i] = detail;
            rowBackgrounds[i] = bg;
        }

        statusBanner = new TextView(context);
        statusBanner.setGravity(Gravity.CENTER);
        statusBanner.setMinHeight(dp(34));
        statusBanner.setPadding(dp(12), dp(6), dp(12), dp(6));
        statusBanner.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        statusBanner.setMaxLines(1);
        statusBanner.setEllipsize(TextUtils.TruncateAt.END);
        statusBackground = roundedRect(0, 0, 0, dp(8));
        statusBanner.setBackground(statusBackground);
        LinearLayout.LayoutParams statusParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        statusParams.topMargin = dp(10);
        card.addView(statusBanner, statusParams);

        LayoutParams cardParams = new LayoutParams(cardWidth, LayoutParams.WRAP_CONTENT, Gravity.CENTER);
        addView(card, cardParams);
    }

    /** Updates all row highlights, state metadata, and the inline status banner from {@code model}. */
    void render(PauseMenuModel model) {
        PauseMenuModel.Action[] actions = PauseMenuModel.Action.values();
        int selected = model.selectedIndex();
        boolean loadEnabled = model.isLoadEnabled();
        long nowMs = System.currentTimeMillis();
        ZoneId zone = ZoneId.systemDefault();
        Locale locale = Locale.getDefault();
        int borderWidth = Math.max(1, dp(1));

        for (int i = 0; i < actions.length; i++) {
            PauseMenuModel.Action action = actions[i];
            boolean active = i == selected;
            boolean disabled = action == PauseMenuModel.Action.LOAD_STATE && !loadEnabled;

            GradientDrawable bg = rowBackgrounds[i];
            if (active) {
                if (disabled) {
                    bg.setColor(ROW_DISABLED_ACTIVE_FILL);
                    bg.setStroke(borderWidth, ROW_DISABLED_ACTIVE_BORDER);
                } else if (action == PauseMenuModel.Action.QUIT) {
                    bg.setColor(ROW_QUIT_ACTIVE_FILL);
                    bg.setStroke(borderWidth, ROW_QUIT_ACTIVE_BORDER);
                } else {
                    bg.setColor(ROW_ACTIVE_FILL);
                    bg.setStroke(borderWidth, ROW_ACTIVE_BORDER);
                }
            } else {
                bg.setColor(0);
                bg.setStroke(0, 0);
            }

            TextView label = rowLabels[i];
            label.setTypeface(Typeface.SANS_SERIF, active ? Typeface.BOLD : Typeface.NORMAL);
            if (disabled) {
                label.setTextColor(active ? TEXT_DISABLED_ACTIVE : TEXT_DISABLED);
            } else if (active && action == PauseMenuModel.Action.QUIT) {
                label.setTextColor(TEXT_QUIT_ACTIVE);
            } else {
                label.setTextColor(active ? TEXT_ACTIVE : TEXT_INACTIVE);
            }

            TextView detail = rowDetails[i];
            if (action == PauseMenuModel.Action.LOAD_STATE) {
                detail.setText(model.loadSubtitle(nowMs, zone, locale));
                if (disabled) {
                    detail.setTextColor(active ? DETAIL_DISABLED_ACTIVE : DETAIL_DISABLED);
                } else {
                    detail.setTextColor(active ? DETAIL_ACTIVE : DETAIL_INACTIVE);
                }
            } else if (action == PauseMenuModel.Action.FAST_FORWARD) {
                detail.setText(model.fastSpeedLabel());
                detail.setTextColor(active ? TEXT_ACTIVE : DETAIL_INACTIVE);
                speedBadgeBackground.setColor(active ? SPEED_PILL_ACTIVE : SPEED_PILL_INACTIVE);
            }
        }

        renderStatus(model, borderWidth);
    }

    private void renderStatus(PauseMenuModel model, int borderWidth) {
        PauseMenuModel.StatusTone tone = model.statusTone();
        if (tone == PauseMenuModel.StatusTone.NONE || model.statusText().isEmpty()) {
            statusBanner.setText(IDLE_HINT);
            statusBanner.setTypeface(Typeface.SANS_SERIF, Typeface.NORMAL);
            statusBanner.setTextColor(HINT_COLOR);
            statusBackground.setColor(0);
            statusBackground.setStroke(0, 0);
            return;
        }
        statusBanner.setText(model.statusText());
        statusBanner.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
        switch (tone) {
            case SUCCESS:
                statusBanner.setTextColor(STATUS_SUCCESS_TEXT);
                statusBackground.setColor(STATUS_SUCCESS_FILL);
                statusBackground.setStroke(borderWidth, STATUS_SUCCESS_BORDER);
                break;
            case ERROR:
                statusBanner.setTextColor(STATUS_ERROR_TEXT);
                statusBackground.setColor(STATUS_ERROR_FILL);
                statusBackground.setStroke(borderWidth, STATUS_ERROR_BORDER);
                break;
            default:
                statusBanner.setTextColor(STATUS_INFO_TEXT);
                statusBackground.setColor(STATUS_INFO_FILL);
                statusBackground.setStroke(borderWidth, STATUS_INFO_BORDER);
                break;
        }
    }

    private GradientDrawable roundedRect(int fillColor, int strokeColor, int strokeWidthPx, float radiusPx) {
        GradientDrawable drawable = new GradientDrawable();
        drawable.setShape(GradientDrawable.RECTANGLE);
        drawable.setCornerRadius(radiusPx);
        drawable.setColor(fillColor);
        if (strokeWidthPx > 0 && strokeColor != 0) {
            drawable.setStroke(strokeWidthPx, strokeColor);
        }
        return drawable;
    }

    private int dp(int value) {
        return Math.round(value * density);
    }
}
