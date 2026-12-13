/****************************************************************************
** Meta object code from reading C++ file 'Document.h'
**
** Created by: The Qt Meta Object Compiler version 68 (Qt 6.4.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <memory>
#include "../../../core/document/Document.h"
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'Document.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 68
#error "This file was generated using the moc from 6.4.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
namespace {
struct qt_meta_stringdata_nexus__Document_t {
    uint offsetsAndSizes[34];
    char stringdata0[16];
    char stringdata1[14];
    char stringdata2[1];
    char stringdata3[23];
    char stringdata4[8];
    char stringdata5[14];
    char stringdata6[11];
    char stringdata7[6];
    char stringdata8[5];
    char stringdata9[20];
    char stringdata10[6];
    char stringdata11[20];
    char stringdata12[18];
    char stringdata13[12];
    char stringdata14[13];
    char stringdata15[11];
    char stringdata16[4];
};
#define QT_MOC_LITERAL(ofs, len) \
    uint(sizeof(qt_meta_stringdata_nexus__Document_t::offsetsAndSizes) + ofs), len 
Q_CONSTINIT static const qt_meta_stringdata_nexus__Document_t qt_meta_stringdata_nexus__Document = {
    {
        QT_MOC_LITERAL(0, 15),  // "nexus::Document"
        QT_MOC_LITERAL(16, 13),  // "layersChanged"
        QT_MOC_LITERAL(30, 0),  // ""
        QT_MOC_LITERAL(31, 22),  // "layerPropertiesChanged"
        QT_MOC_LITERAL(54, 7),  // "layerId"
        QT_MOC_LITERAL(62, 13),  // "framesChanged"
        QT_MOC_LITERAL(76, 10),  // "celChanged"
        QT_MOC_LITERAL(87, 5),  // "frame"
        QT_MOC_LITERAL(93, 4),  // "rect"
        QT_MOC_LITERAL(98, 19),  // "currentFrameChanged"
        QT_MOC_LITERAL(118, 5),  // "index"
        QT_MOC_LITERAL(124, 19),  // "currentLayerChanged"
        QT_MOC_LITERAL(144, 17),  // "editTargetChanged"
        QT_MOC_LITERAL(162, 11),  // "keysChanged"
        QT_MOC_LITERAL(174, 12),  // "pivotChanged"
        QT_MOC_LITERAL(187, 10),  // "fpsChanged"
        QT_MOC_LITERAL(198, 3)   // "fps"
    },
    "nexus::Document",
    "layersChanged",
    "",
    "layerPropertiesChanged",
    "layerId",
    "framesChanged",
    "celChanged",
    "frame",
    "rect",
    "currentFrameChanged",
    "index",
    "currentLayerChanged",
    "editTargetChanged",
    "keysChanged",
    "pivotChanged",
    "fpsChanged",
    "fps"
};
#undef QT_MOC_LITERAL
} // unnamed namespace

Q_CONSTINIT static const uint qt_meta_data_nexus__Document[] = {

 // content:
      10,       // revision
       0,       // classname
       0,    0, // classinfo
      10,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
      10,       // signalCount

 // signals: name, argc, parameters, tag, flags, initial metatype offsets
       1,    0,   74,    2, 0x06,    1 /* Public */,
       3,    1,   75,    2, 0x06,    2 /* Public */,
       5,    0,   78,    2, 0x06,    4 /* Public */,
       6,    3,   79,    2, 0x06,    5 /* Public */,
       9,    1,   86,    2, 0x06,    9 /* Public */,
      11,    1,   89,    2, 0x06,   11 /* Public */,
      12,    0,   92,    2, 0x06,   13 /* Public */,
      13,    0,   93,    2, 0x06,   14 /* Public */,
      14,    0,   94,    2, 0x06,   15 /* Public */,
      15,    1,   95,    2, 0x06,   16 /* Public */,

 // signals: parameters
    QMetaType::Void,
    QMetaType::Void, QMetaType::Int,    4,
    QMetaType::Void,
    QMetaType::Void, QMetaType::Int, QMetaType::Int, QMetaType::QRect,    7,    4,    8,
    QMetaType::Void, QMetaType::Int,   10,
    QMetaType::Void, QMetaType::Int,    4,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void, QMetaType::Int,   16,

       0        // eod
};

Q_CONSTINIT const QMetaObject nexus::Document::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_meta_stringdata_nexus__Document.offsetsAndSizes,
    qt_meta_data_nexus__Document,
    qt_static_metacall,
    nullptr,
    qt_incomplete_metaTypeArray<qt_meta_stringdata_nexus__Document_t,
        // Q_OBJECT / Q_GADGET
        QtPrivate::TypeAndForceComplete<Document, std::true_type>,
        // method 'layersChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'layerPropertiesChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>,
        // method 'framesChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'celChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QRect &, std::false_type>,
        // method 'currentFrameChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>,
        // method 'currentLayerChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>,
        // method 'editTargetChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'keysChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'pivotChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'fpsChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>
    >,
    nullptr
} };

void nexus::Document::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<Document *>(_o);
        (void)_t;
        switch (_id) {
        case 0: _t->layersChanged(); break;
        case 1: _t->layerPropertiesChanged((*reinterpret_cast< std::add_pointer_t<int>>(_a[1]))); break;
        case 2: _t->framesChanged(); break;
        case 3: _t->celChanged((*reinterpret_cast< std::add_pointer_t<int>>(_a[1])),(*reinterpret_cast< std::add_pointer_t<int>>(_a[2])),(*reinterpret_cast< std::add_pointer_t<QRect>>(_a[3]))); break;
        case 4: _t->currentFrameChanged((*reinterpret_cast< std::add_pointer_t<int>>(_a[1]))); break;
        case 5: _t->currentLayerChanged((*reinterpret_cast< std::add_pointer_t<int>>(_a[1]))); break;
        case 6: _t->editTargetChanged(); break;
        case 7: _t->keysChanged(); break;
        case 8: _t->pivotChanged(); break;
        case 9: _t->fpsChanged((*reinterpret_cast< std::add_pointer_t<int>>(_a[1]))); break;
        default: ;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (Document::*)();
            if (_t _q_method = &Document::layersChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 0;
                return;
            }
        }
        {
            using _t = void (Document::*)(int );
            if (_t _q_method = &Document::layerPropertiesChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 1;
                return;
            }
        }
        {
            using _t = void (Document::*)();
            if (_t _q_method = &Document::framesChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 2;
                return;
            }
        }
        {
            using _t = void (Document::*)(int , int , const QRect & );
            if (_t _q_method = &Document::celChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 3;
                return;
            }
        }
        {
            using _t = void (Document::*)(int );
            if (_t _q_method = &Document::currentFrameChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 4;
                return;
            }
        }
        {
            using _t = void (Document::*)(int );
            if (_t _q_method = &Document::currentLayerChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 5;
                return;
            }
        }
        {
            using _t = void (Document::*)();
            if (_t _q_method = &Document::editTargetChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 6;
                return;
            }
        }
        {
            using _t = void (Document::*)();
            if (_t _q_method = &Document::keysChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 7;
                return;
            }
        }
        {
            using _t = void (Document::*)();
            if (_t _q_method = &Document::pivotChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 8;
                return;
            }
        }
        {
            using _t = void (Document::*)(int );
            if (_t _q_method = &Document::fpsChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 9;
                return;
            }
        }
    }
}

const QMetaObject *nexus::Document::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *nexus::Document::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_nexus__Document.stringdata0))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int nexus::Document::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 10)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 10;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 10)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 10;
    }
    return _id;
}

// SIGNAL 0
void nexus::Document::layersChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void nexus::Document::layerPropertiesChanged(int _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 1, _a);
}

// SIGNAL 2
void nexus::Document::framesChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void nexus::Document::celChanged(int _t1, int _t2, const QRect & _t3)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))), const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t2))), const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t3))) };
    QMetaObject::activate(this, &staticMetaObject, 3, _a);
}

// SIGNAL 4
void nexus::Document::currentFrameChanged(int _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 4, _a);
}

// SIGNAL 5
void nexus::Document::currentLayerChanged(int _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 5, _a);
}

// SIGNAL 6
void nexus::Document::editTargetChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}

// SIGNAL 7
void nexus::Document::keysChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 7, nullptr);
}

// SIGNAL 8
void nexus::Document::pivotChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 8, nullptr);
}

// SIGNAL 9
void nexus::Document::fpsChanged(int _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 9, _a);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE
