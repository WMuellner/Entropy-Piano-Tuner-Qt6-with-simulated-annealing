#include "qtxmlwriter.h"

DECLARE_XML_WRITER_INTERFACE(QtXmlWriter)

QtXmlWriter::QtXmlWriter()
    : XmlWriterInterface(), mString(), mWriter(&mString) {

  mWriter.setAutoFormatting(true);
}

bool QtXmlWriter::open() { return mWriter.hasError() == false; }

std::wstring QtXmlWriter::close() { return mString.toStdWString(); }

bool QtXmlWriter::hasError() { return mWriter.hasError(); }

void QtXmlWriter::writeStartDocument() { mWriter.writeStartDocument(); }

void QtXmlWriter::writeEndDocument() { mWriter.writeEndDocument(); }

void QtXmlWriter::writeStartElement(const std::string &name) {
  mWriter.writeStartElement(QString::fromStdString(name));
}

void QtXmlWriter::writeEndElement() { mWriter.writeEndElement(); }

void QtXmlWriter::writeAttribute(const std::string &name, const double &value) {
  mWriter.writeAttribute(QString::fromStdString(name), QString::number(value));
}

void QtXmlWriter::writeAttribute(const std::string &name, const int &value) {
  mWriter.writeAttribute(QString::fromStdString(name), QString::number(value));
}

void QtXmlWriter::writeAttribute(const std::string &name,
                                 const std::string &value) {
  mWriter.writeAttribute(QString::fromStdString(name),
                         QString::fromStdString(value));
}

void QtXmlWriter::writeAttribute(const std::string &name,
                                 const std::wstring &value) {
  mWriter.writeAttribute(QString::fromStdString(name),
                         QString::fromStdWString(value));
}

void QtXmlWriter::writeAttribute(const std::string &name, const bool &value) {
  mWriter.writeAttribute(QString::fromStdString(name), value ? "1" : "0");
}

void QtXmlWriter::writeTextElement(const std::string &name,
                                   const std::string &value) {
  mWriter.writeTextElement(QString::fromStdString(name),
                           QString::fromStdString(value));
}

void QtXmlWriter::writeTextElement(const std::string &name,
                                   const std::wstring &value) {
  mWriter.writeTextElement(QString::fromStdString(name),
                           QString::fromStdWString(value));
}

void QtXmlWriter::writeDoubleListElement(const std::string &name,
                                         const std::vector<double> &values,
                                         const std::string &separator) {
  // A piano file contains about a million of these numbers. QString::number is
  // several times faster than a text stream and writes the same digits.
  const QString space = QString::fromStdString(separator);
  QString text;
  text.reserve(static_cast<qsizetype>(values.size()) * 13);
  for (size_t i = 0; i < values.size(); ++i) {
    if (i > 0) {
      text += space;
    }
    text += QString::number(values[i]);
  }

  mWriter.writeTextElement(QString::fromStdString(name), text);
}

void QtXmlWriter::writeCharacters(const double &value) {
  mWriter.writeCharacters(QString::number(value));
}

void QtXmlWriter::writeCharacters(const std::string &value) {
  mWriter.writeCharacters(QString::fromStdString(value));
}

void QtXmlWriter::writeCharacters(const std::wstring &value) {
  mWriter.writeCharacters(QString::fromStdWString(value));
}
