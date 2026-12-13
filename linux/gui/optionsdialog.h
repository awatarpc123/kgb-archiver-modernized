// optionsdialog.h - "Options": language, theme, recent archives, file manager and the state of the desktop integration.
#pragma once
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;
class QTabWidget;

class OptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit OptionsDialog(QWidget *parent = nullptr);
    void setCurrentTab(int index);
    void accept() override;

    // the state of the integration items: {description, installed, detail}
    struct IntegrationItem {
        QString what;
        bool installed;
        QString detail;
    };
    static QList<IntegrationItem> integrationState();

    bool languageChanged() const { return m_languageChanged; }

private:
    QTabWidget *m_tabs;
    QComboBox *m_language, *m_theme;
    QCheckBox *m_saveLayout, *m_hidden, *m_archivesInTree, *m_groups, *m_confirmDelete;
    QSpinBox *m_recent;
    QString m_oldLanguage;
    bool m_languageChanged = false;
};
