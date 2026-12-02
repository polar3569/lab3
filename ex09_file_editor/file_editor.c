#include <gtk/gtk.h>

typedef struct {
    GtkEntry *path;
    GtkTextBuffer *buffer;
    GtkLabel *status;
} Editor;

static void show_status(Editor *editor, const char *prefix, const char *detail)
{
    char *message = g_strdup_printf("%s: %s", prefix, detail);
    gtk_label_set_text(editor->status, message);
    g_free(message);
}

static void open_file(GtkButton *button, gpointer data)
{
    (void)button;
    Editor *editor = data;
    const char *path = gtk_editable_get_text(GTK_EDITABLE(editor->path));
    char *contents = NULL;
    gsize length = 0;
    GError *error = NULL;

    if (*path == '\0') {
        gtk_label_set_text(editor->status, "열 파일의 이름을 입력하세요.");
        return;
    }

    if (!g_file_get_contents(path, &contents, &length, &error)) {
        show_status(editor, "열기 실패", error->message);
        g_clear_error(&error);
        return;
    }

    if (length > G_MAXINT || !g_utf8_validate(contents, (gssize)length, NULL)) {
        gtk_label_set_text(editor->status, "열 수 있는 UTF-8 텍스트 파일이 아닙니다.");
        g_free(contents);
        return;
    }

    gtk_text_buffer_set_text(editor->buffer, contents, (gint)length);
    show_status(editor, "열기 완료", path);
    g_free(contents);
}

static void save_file(GtkButton *button, gpointer data)
{
    (void)button;
    Editor *editor = data;
    const char *path = gtk_editable_get_text(GTK_EDITABLE(editor->path));
    GtkTextIter start, end;
    GError *error = NULL;

    if (*path == '\0') {
        gtk_label_set_text(editor->status, "저장할 파일의 이름을 입력하세요.");
        return;
    }

    gtk_text_buffer_get_bounds(editor->buffer, &start, &end);
    char *text = gtk_text_buffer_get_text(editor->buffer, &start, &end, TRUE);

    if (g_file_set_contents(path, text, -1, &error)) {
        show_status(editor, "저장 완료", path);
    } else {
        show_status(editor, "저장 실패", error->message);
        g_clear_error(&error);
    }
    g_free(text);
}

static void activate(GtkApplication *app, gpointer data)
{
    (void)data;
    GtkWidget *window = gtk_application_window_new(app);
    GtkWidget *layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    GtkWidget *toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *path = gtk_entry_new();
    GtkWidget *open = gtk_button_new_with_label("열기");
    GtkWidget *save = gtk_button_new_with_label("저장");
    GtkWidget *scroll = gtk_scrolled_window_new();
    GtkWidget *view = gtk_text_view_new();
    GtkWidget *status = gtk_label_new("파일 이름을 입력하고 열기를 누르세요.");

    gtk_window_set_title(GTK_WINDOW(window), "Lab3 실습 9 - 텍스트 편집기");
    gtk_window_set_default_size(GTK_WINDOW(window), 600, 380);
    gtk_widget_set_margin_top(layout, 12);
    gtk_widget_set_margin_bottom(layout, 12);
    gtk_widget_set_margin_start(layout, 12);
    gtk_widget_set_margin_end(layout, 12);

    gtk_editable_set_text(GTK_EDITABLE(path), "sample.txt");
    gtk_widget_set_hexpand(path, TRUE);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
    gtk_label_set_xalign(GTK_LABEL(status), 0.0);
    gtk_label_set_wrap(GTK_LABEL(status), TRUE);

    gtk_box_append(GTK_BOX(toolbar), path);
    gtk_box_append(GTK_BOX(toolbar), open);
    gtk_box_append(GTK_BOX(toolbar), save);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), view);
    gtk_box_append(GTK_BOX(layout), toolbar);
    gtk_box_append(GTK_BOX(layout), scroll);
    gtk_box_append(GTK_BOX(layout), status);
    gtk_window_set_child(GTK_WINDOW(window), layout);

    Editor *editor = g_new0(Editor, 1);
    editor->path = GTK_ENTRY(path);
    editor->buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
    editor->status = GTK_LABEL(status);

    g_object_set_data_full(G_OBJECT(window), "editor", editor, g_free);
    g_signal_connect(open, "clicked", G_CALLBACK(open_file), editor);
    g_signal_connect(save, "clicked", G_CALLBACK(save_file), editor);
    gtk_window_present(GTK_WINDOW(window));
}

int main(int argc, char **argv)
{
    GtkApplication *app = gtk_application_new("org.lab3.fileeditor", 0);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
