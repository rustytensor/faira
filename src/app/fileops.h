// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "jobqueue.h"
#include "undohistory.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

#include <functional>
#include <optional>

class QMimeData;

// The window's file operations and every decision about them: what the keys copy, cut, paste,
// rename, make, trash, undo and redo; the system clipboard, shared with other programs; the
// question asked when a name is taken; the progress strip; the messages. The work itself runs
// in the core's job queue, off the UI thread. QML only shows what this says.
class FileOps : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The browser makes the file operations; QML only shows them.")

    Q_PROPERTY(bool showProgress READ showProgress NOTIFY progressChanged)
    Q_PROPERTY(QString progressTitle READ progressTitle NOTIFY progressChanged)
    Q_PROPERTY(QString progressDetail READ progressDetail NOTIFY progressChanged)
    Q_PROPERTY(double progressFraction READ progressFraction NOTIFY progressChanged)
    Q_PROPERTY(bool stopping READ stopping NOTIFY progressChanged)

    Q_PROPERTY(bool asking READ asking NOTIFY clashChanged)
    Q_PROPERTY(QString clashTitle READ clashTitle NOTIFY clashChanged)
    Q_PROPERTY(QString clashOld READ clashOld NOTIFY clashChanged)
    Q_PROPERTY(QString clashNew READ clashNew NOTIFY clashChanged)
    Q_PROPERTY(int clashButton READ clashButton WRITE setClashButton NOTIFY clashChanged)
    Q_PROPERTY(bool clashForAll READ clashForAll WRITE setClashForAll NOTIFY clashChanged)
    Q_PROPERTY(bool clashOffersForAll READ clashOffersForAll NOTIFY clashChanged)
    Q_PROPERTY(bool clashCanMerge READ clashCanMerge NOTIFY clashChanged)
    // The two of the clash, each a map: path, name, isDir, category, sizeText, modified (the
    // date), modifiedText (the exact form).
    Q_PROPERTY(QVariantMap clashOldFile READ clashOldFile NOTIFY clashChanged)
    Q_PROPERTY(QVariantMap clashNewFile READ clashNewFile NOTIFY clashChanged)
    // How many of the job's items are still to come after this one (for "Do this for the
    // remaining N"); 0 when this is the last.
    Q_PROPERTY(int clashRemaining READ clashRemaining NOTIFY clashChanged)
    // What the last operation did, said briefly ("Moved “todo.txt” to the trash"), with Undo:
    // empty when there is nothing to say. toastSerial goes up by one with each, so the same
    // words twice still show again.
    Q_PROPERTY(QString toastText READ toastText NOTIFY toastChanged)
    Q_PROPERTY(int toastSerial READ toastSerial NOTIFY toastChanged)

    Q_PROPERTY(bool editing READ editing NOTIFY editingChanged)
    Q_PROPERTY(QString editingPath READ editingPath NOTIFY editingChanged)
    Q_PROPERTY(QString editingName READ editingName NOTIFY editingChanged)
    // Where the name's stem ends: before its last extension ("todo" of "todo.txt",
    // "archive.tar" of "archive.tar.gz"), or the whole name for a folder, a dot file or a name
    // with no dot. The editor selects that much.
    Q_PROPERTY(int editingStem READ editingStem NOTIFY editingChanged)

    Q_PROPERTY(QString message READ message NOTIFY messageChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString undoText READ undoText NOTIFY historyChanged)
    Q_PROPERTY(QString redoText READ redoText NOTIFY historyChanged)

public:
    // The clash dialog's buttons, left to right. Merge is there only when a folder meets a folder.
    enum ClashButton { SkipButton, KeepBothButton, ReplaceButton, MergeButton };
    Q_ENUM(ClashButton)

    // The two clipboard formats other file managers read and write.
    static constexpr const char *uriListType = "text/uri-list";
    static constexpr const char *gnomeFilesType = "x-special/gnome-copied-files";

    explicit FileOps(QObject *parent = nullptr);
    ~FileOps() override;

    Faira::JobQueue &queue() { return m_queue; }
    Faira::UndoHistory &history() { return m_history; }

    // Puts paths on the system clipboard, to be copied or (cut) moved where they are pasted.
    void copy(const QStringList &paths, bool cut);
    // Copies or moves what the clipboard holds (from this program or another) into folder.
    // False when it holds no local files.
    bool paste(const QString &folder);
    void trash(const QStringList &paths);
    // Puts things from a trash (paths in a trash's files/) back where they came from; a taken
    // name is asked about, as a paste's is.
    void restore(const QStringList &trashedPaths);
    // Deletes for good, after the person was asked; things in a trash lose their info file too.
    void deleteForGood(const QStringList &paths);
    void newFolder(const QString &folder);
    // Puts an earlier version (a copy in a snapshot) back in the live file's place, the live one
    // going to the trash first; or, asCopy, copies it beside the live file under a dated name.
    void restoreVersion(const QString &copyPath, const QString &livePath, const QDateTime &date,
                        bool asCopy);
    void undo();
    void redo();

    // The inline name editor. startRename puts it on path; commitRename gives the new name
    // (a taken or impossible name keeps the editor open, with a message saying why).
    void startRename(const QString &path);
    Q_INVOKABLE void commitRename(const QString &name);
    Q_INVOKABLE void cancelRename();
    bool editing() const { return !m_editingPath.isEmpty(); }
    QString editingPath() const { return m_editingPath; }
    QString editingName() const;
    int editingStem() const;

    // Progress of the job running now.
    bool showProgress() const { return m_showProgress; }
    QString progressTitle() const;
    QString progressDetail() const;
    double progressFraction() const;
    bool stopping() const;
    // Stops the job running now and those waiting.
    Q_INVOKABLE void stop();
    bool busy() const { return m_queue.activeCount() > 0; }
    // Runs a job made elsewhere (the window's test hook) as the operations' own run: its
    // progress, its strip, its toast.
    void startJob(Faira::FileJob *job);
    // Shows the strip as a copy at this point would show it, with no job behind it, until a
    // job runs: for pictures of the window, since a real copy is often over before a frame.
    void showProgressAt(qint64 bytesDone, qint64 bytesTotal, qint64 itemsDone, qint64 itemsTotal,
                        int secondsLeft);

    // A name clash the running job waits on.
    bool asking() const { return !m_asking.isNull(); }
    QString clashTitle() const;
    QString clashOld() const;
    QString clashNew() const;
    int clashButton() const { return m_clashButton; }
    void setClashButton(int button);
    bool clashForAll() const { return m_clashForAll; }
    void setClashForAll(bool on);
    bool clashOffersForAll() const;
    // A folder meets a folder: Merge is offered (and chosen at first).
    bool clashCanMerge() const;
    QVariantMap clashOldFile() const;
    QVariantMap clashNewFile() const;
    int clashRemaining() const;
    // Stops the job that asks, changing nothing more.
    Q_INVOKABLE void cancelClash();
    QString toastText() const { return m_toastText; }
    int toastSerial() const { return m_toastSerial; }
    // A toast about something that is not a file operation (a folder pinned), whose Undo runs
    // `undo` instead of Edit > Undo.
    void toastWith(const QString &text, std::function<void()> undo);
    // The toast's Undo: its own undo, or else Edit > Undo for the operation it is about.
    Q_INVOKABLE void undoToast();
    // Answers with this button (a ClashButton), or with the one chosen when -1.
    Q_INVOKABLE void answerClash(int button = -1);
    // A key while the clash is asked. Returns true when used (every key is, while asking).
    bool clashKey(int key, Qt::KeyboardModifiers mods);

    QString message() const { return m_message; }
    void say(const QString &message);
    Q_INVOKABLE void dismissMessage();

    bool canUndo() const { return m_history.canUndo(); }
    bool canRedo() const { return m_history.canRedo(); }
    QString undoText() const { return m_history.undoText(); }
    QString redoText() const { return m_history.redoText(); }

    // The clipboard contents other programs understand, and what they mean.
    static QMimeData *mimeFor(const QStringList &paths, bool cut);
    static QStringList pathsIn(const QMimeData *data, bool *cut);

signals:
    // The cursor should go to this path once it is shown (something made, pasted or put back).
    // With edit set, its name is edited once the cursor is on it (a new folder).
    void land(const QString &path, bool edit);
    // A finished job (a move, a rename, an undo of one) put `from` at `to`.
    void moved(const QString &from, const QString &to);
    void progressChanged();
    void clashChanged();
    void toastChanged();
    void editingChanged();
    void messageChanged();
    void historyChanged();

private:
    void run(Faira::FileJob *job);
    void watch(Faira::FileJob *job);
    void landAfter(Faira::FileJob *job);
    void jobEnded(Faira::FileJob *job);
    void clashAsked(Faira::FileJob *job);
    void updateProgress();
    void reportFailures(Faira::FileJob *job);
    // The toast for a finished job, from what it did.
    void toastFor(const Faira::FileJob *job);
    Faira::FileJob *runningJob() const;

    Faira::JobQueue m_queue;
    Faira::UndoHistory m_history;

    QPointer<Faira::FileJob> m_asking;
    int m_clashButton = KeepBothButton;
    bool m_clashForAll = false;
    QString m_toastText;
    int m_toastSerial = 0;
    std::function<void()> m_toastUndo;

    QString m_editingPath;
    QString m_message;
    QTimer m_messageTimer;

    bool m_showProgress = false;
    QTimer m_progressTimer; // shows the strip for a job that runs a while
    QTimer m_cleanup;
    QPointer<Faira::FileJob> m_running;
    QElapsedTimer m_runningFor;
    // What showProgressAt() set, shown while no job runs.
    struct ShownProgress
    {
        qint64 bytesDone = 0;
        qint64 bytesTotal = 0;
        qint64 itemsDone = 0;
        qint64 itemsTotal = 0;
        int secondsLeft = -1;
    };
    std::optional<ShownProgress> m_shown;
    // A cut whose move is under way: once it is done, the clipboard is cleared if it still
    // holds that cut (the files are no longer where it says).
    QStringList m_cutPaths;
};
