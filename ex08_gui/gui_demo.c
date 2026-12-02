#include <gtk/gtk.h>

static void greet(GtkButton *button, gpointer data)
{
    (void)button;
    GtkWidget *entry = GTK_WIDGET(data);
    GtkLabel *result = g_object_get_data(G_OBJECT(entry), "result");
    const char *name = gtk_editable_get_text(GTK_EDITABLE(entry));

    if (*name == '\0') {
        gtk_label_set_text(result, "이름을 입력해 주세요.");
        return;
    }

    char *message = g_strdup_printf("안녕하세요, %s님!", name);
    gtk_label_set_text(result, message);
    g_free(message);
}

static void open_window(GtkApplication *app, gpointer data)
{
    (void)data;
    GtkWidget *window = gtk_application_window_new(app);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *entry = gtk_entry_new();
    GtkWidget *button = gtk_button_new_with_label("인사하기");
    GtkWidget *result = gtk_label_new("입력 결과가 여기에 표시됩니다.");

    gtk_window_set_title(GTK_WINDOW(window), "Lab3 실습 8 - GTK 4");
    gtk_window_set_default_size(GTK_WINDOW(window), 360, 180);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "이름을 입력하세요");

    gtk_box_append(GTK_BOX(box), entry);
    gtk_box_append(GTK_BOX(box), button);
    gtk_box_append(GTK_BOX(box), result);
    gtk_window_set_child(GTK_WINDOW(window), box);

    g_object_set_data(G_OBJECT(entry), "result", result);
    g_signal_connect(button, "clicked", G_CALLBACK(greet), entry);
    gtk_window_present(GTK_WINDOW(window));
}

int main(int argc, char **argv)
{
    GtkApplication *app = gtk_application_new("org.lab3.guidemo", 0);
    g_signal_connect(app, "activate", G_CALLBACK(open_window), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
