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
            #[cfg(target_os = "vita")]
            VFile::VfsFile(file) => seek_keeping_buffer(file, pos),
            #[cfg(not(target_os = "vita"))]
            VFile::VfsFile(file) => file.seek(pos),
            VFile::File(file) => file.seek(pos),
            #[cfg(target_os = "vita")]
            VFile::BufFile(read) => seek_keeping_buffer(read, pos),
            #[cfg(not(target_os = "vita"))]
            VFile::BufFile(read) => read.seek(pos),
            VFile::BufWriteFile(file) => file.seek(pos),
        }
    }
}

/// `BufReader::seek` always drops its buffer, so seek-then-small-read patterns cost one
/// card read each on the Vita. `seek_relative` keeps the buffer when the target is inside it.
#[cfg(target_os = "vita")]
fn seek_keeping_buffer<R: Read + Seek>(
    reader: &mut BufReader<R>,
    pos: std::io::SeekFrom,
) -> std::io::Result<u64> {
    let offset = match pos {
        std::io::SeekFrom::Current(n) => n,
        std::io::SeekFrom::Start(target) => {
            let current = reader.stream_position()?;
            i64::try_from(target).expect("i64") - i64::try_from(current).expect("i64")
        }
        std::io::SeekFrom::End(_) => return reader.seek(pos),
    };
    reader.seek_relative(offset)?;
    reader.stream_position()
}

fn buffered_write_len(file: &BufWriter<File>) -> std::io::Result<u64> {
    let on_disk = file.get_ref().metadata()?.len();
    let end_of_buffer = (&*file.get_ref()).stream_position()? + file.buffer().len() as u64;
    Ok(on_disk.max(end_of_buffer))
}
