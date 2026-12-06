use std::{
    fs::File,
    io::{BufReader, BufWriter, Read, Seek, Write},
};

use crate::vfs::VfsFile;

pub enum VFile {
    VfsFile(BufReader<Box<dyn VfsFile>>),
    File(File),
    BufFile(BufReader<File>),
    BufWriteFile(BufWriter<File>),
}

impl From<File> for VFile {
    fn from(f: File) -> Self {
        VFile::File(f)
    }
}

impl From<Box<dyn VfsFile>> for VFile {
    fn from(f: Box<dyn VfsFile>) -> Self {
        VFile::VfsFile(BufReader::new(f))
    }
}

impl VFile {
    pub fn buf_file(f: File) -> Self {
        VFile::BufFile(BufReader::new(f))
    }

    pub fn buf_write_file(f: File) -> Self {
        VFile::BufWriteFile(BufWriter::with_capacity(64 * 1024, f))
    }

    pub fn len(&self) -> std::io::Result<u64> {
        match self {
            VFile::VfsFile(file) => file.get_ref().len(),
            VFile::File(file) => file.metadata().map(|m| m.len()),
            VFile::BufFile(file) => file.get_ref().metadata().map(|m| m.len()),
            VFile::BufWriteFile(file) => buffered_write_len(file),
        }
    }

    pub fn is_empty(&self) -> std::io::Result<bool> {
        self.len().map(|l| l == 0)
    }
}

impl Read for VFile {
    fn read(&mut self, buf: &mut [u8]) -> std::io::Result<usize> {
        match self {
            VFile::VfsFile(file) => file.read(buf),
            VFile::File(file) => file.read(buf),
            VFile::BufFile(read) => read.read(buf),
            VFile::BufWriteFile(_) => Err(std::io::Error::new(
                std::io::ErrorKind::PermissionDenied,
                "Attempted to read from a file opened with write permissions",
            )),
        }
    }
}

impl Write for VFile {
    fn write(&mut self, buf: &[u8]) -> std::io::Result<usize> {
        match self {
            VFile::File(file) => file.write(buf),
            VFile::BufWriteFile(file) => file.write(buf),
            VFile::BufFile(_) | VFile::VfsFile(_) => Err(std::io::Error::new(
                std::io::ErrorKind::PermissionDenied,
                "Attempted to write to a file opened with read permissions",
            )),
        }
    }

    fn flush(&mut self) -> std::io::Result<()> {
        match self {
            VFile::File(file) => file.flush(),
            VFile::BufWriteFile(file) => file.flush(),
            VFile::BufFile(_) | VFile::VfsFile(_) => Err(std::io::Error::new(
                std::io::ErrorKind::PermissionDenied,
                "Attempted to flush a file opened with read permissions",
            )),
        }
    }
}

impl Seek for VFile {
    fn seek(&mut self, pos: std::io::SeekFrom) -> std::io::Result<u64> {
        match self {
            VFile::VfsFile(file) => file.seek(pos),
            VFile::File(file) => file.seek(pos),
            VFile::BufFile(read) => read.seek(pos),
            VFile::BufWriteFile(file) => file.seek(pos),
        }
    }
}

fn buffered_write_len(file: &BufWriter<File>) -> std::io::Result<u64> {
    let on_disk = file.get_ref().metadata()?.len();
    let end_of_buffer = (&*file.get_ref()).stream_position()? + file.buffer().len() as u64;
    Ok(on_disk.max(end_of_buffer))
}
