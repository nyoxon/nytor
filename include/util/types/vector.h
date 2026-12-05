/// @file vector.h
///
/// @brief Definition of the @b Vector type
///
/// @b Vector is a simple generic and dynamic array and it's probably
/// the most important type in the project. It is so simple
/// that any Vector containing dynamically allocated types
/// must implement a @b Destructor callback function, which
/// will be called to free the memory associated with
/// those elements. Jokes aside, the implementation
/// is actually quite simple and the existence of a
/// destructor function is useful as hell.
///
/// As mentioned above, within @b vector_free, the function
/// will iterate over all elements of the vector and call
/// Vector::destroy for each of them.
///
/// You should pass this function when creating the vector,
/// but the program does not perfom any checks in this regard,
/// after all, the responsability is yours
///
/// The program currently uses one wrapper after another
/// for the types it constructs, making the deallocation of
/// memory for more complex types more convenient.
/// For example:
///
/// editor_free -> vector_free(&editor->files) ->
/// editor_file_free -> file_free -> vector_free(&file->lines) ->
/// line_free -> u32string_free -> vector_free(data)
///
/// This may seem difficult to maintain, but it is simply
/// a matter of defining in advance who is responsible for
/// which memory
///
/// A @b clone callback may be set by the owner when elements require
/// a type-aware copy. Without it, operations that copy elements copy
/// their bytes only. @b Vector cannot infer whether a shallow copy is
/// valid or who owns any resources referenced by those bytes.
///
/// @b vector_push, @b vector_insert and @b vector_replace do not consume
/// their input pointer; they copy the element bytes. If the caller intends
/// to transfer ownership of resources in the copied value, it must treat
/// the source value as relinquished and must not destroy or reuse those
/// resources through the source afterward. This is still a bytewise copy:
/// pointer fields keep the same addresses, and the pointed-to allocations
/// are neither cloned nor transferred automatically. The caller must define
/// which value owns each resource and ensure destruction cannot free the same
/// resource more than once.
///
/// Many of the functions do not return an error; intead,
/// they actually cause the program to crash if something
/// goes wrong :D
///
/// It is expected that the elements within the vector
/// will be of the same type, however, the only thing
/// that this implementation cares about is the size
/// of the type. Therefore, one could certainly create
/// a vector of different types that all have the same size,
/// but why would you? In reality, you can create
/// a vector containing different types of elements that
/// have different sizes, given that @b vector_push
/// does not check the size of the element being added. However,
/// the implementation relies on the invariant that the sizes
/// and types are the same
///
/// @section pointer_invalidation Pointer invalidation
///
/// @b Vector does not track, update or repair pointers into its
/// storage. Whoever holds such a pointer is responsible for knowing
/// when it becomes invalid.
///
/// @b Vector::data points to a contiguous block. Operations that may
/// grow the vector (@b vector_push, @b vector_insert, @b vector_reserve,
/// @b vector_realloc) can call @b realloc and move that block. Operations
/// that insert or remove elements also shift elements inside the block.
/// @b vector_free releases the block.
///
/// Consequently, any pointer obtained from @b vector_get,
/// @b vector_get_const, @b Vector::data, or pointer arithmetic over it:
///
/// - becomes invalid after an operation that may reallocate the vector;
/// - becomes invalid after an insert/remove if it points to a shifted or
///   removed element;
/// - becomes invalid after @b vector_free.
///
/// This applies to the element slots themselves. If an element owns
/// separate heap memory (for example, a @b u32string inside the vector),
/// that inner allocation is a different object with its own lifetime and
/// must be managed by the element's type.
///
/// @warning Do not keep a borrowed element pointer as long-lived state.
/// Re-fetch it by index after any mutation of the vector. If a pointer is
/// needed across a mutation, the holder must guarantee the vector will not
/// reallocate or shift the pointed-to element, or must copy the value first.
///
/// @warning The same rule applies transitively: a type that embeds a
/// @b Vector and exposes pointers/indices derived from it is responsible
/// for updating or invalidating those derived values whenever the vector
/// changes. @b Editor::files with @b editor_get_actual_file is the reference
/// example of this responsibility.
///
/// @author nyoxon
/// @date 2026


#ifndef VECTOR_H
#define VECTOR_H

#include <stddef.h>


/// @brief Pointer to a function that knows how to free
/// a certain portion of memory
///
/// This pointer is mandatory when creating a vector and
/// should be used when the vector's elements were allocated
/// on the heap; otherwise, it can be @b NULL
///
/// When a vector is destroyed, this function is called
/// individually for each element to free the memory
/// associated with it
typedef void (*Destructor)(void*);


/// @brief Type-aware copy callback for one element
///
/// Used by @b vector_clone and @b vector_slice when configured.
/// The callback must initialize @p dst as an independent copy when
/// independent ownership is required. @b Vector does not verify that.
typedef void (*Cloner)(const void* src, void* dst);


/// @brief A generic and dynamic array
///
/// Dynamic means that it can have an arbitrary number
/// of elements; generic means that any value of any
/// type can be stored.
///
/// It is possible to create a generic array in C by using
/// a void* pointer and an @b elem_size. The former must
/// be cast to the correct type when necessary, and the latter
///	must indicate the size of the type that the array
/// stores (sizeof of the type) and this size must be
/// known at compile time.
///
/// It is also necessary for there to be someone
/// (a function) who knows how to deallocate the memory
/// within the vector, given that it is generic and
/// can store practically anything
///
/// @subsection Who is responsible?
///
/// Whoever creates a vector is responsible for its memory
///
/// @invariant The values stored within the vector @b MUST
/// be of the same type and have the same size. There is
/// no automatic verification regarding this: you are the
/// verification, the one responsible and the guarantee
/// that it will happen
typedef struct {
	void* data;
	size_t size;
	size_t capacity;
	size_t elem_size;
	Destructor destroy;
	Cloner clone; // optional, but must be set manually otherwise
} Vector;


/// @var Vector::data
/// A pointer to a contiguous memory segment

/// @var Vector::size
/// How many elements are there in the vector

/// @var Vector::capacity
/// How many elements can be added without needing
/// to reallocate the array

/// @var Vector::elem_size
/// Size of the type stored by the vector, known at compile tile

/// @var Vector::destroy
/// The one who knows how to free the memory inside the vector

/// @var Vector::clone
/// The one who knows how to copy a element of the vector


/// @brief @b Destructor of a @b Vector
///
/// Used when creating a vector of vectors
void vector_destructor(void* ptr);


/// @brief Create a @b Vector
///
/// @param[out] v Pointer to where the vector will be allocated
/// @param[in] elem_size Size of the value will be stored
/// @param[in] destroy A @b Destructor
///
/// @note If the values within the Vector have not been
/// dynamically allocated, @b destroy can (and should) be @b NULL
void vector_init(Vector* v, size_t elem_size, Destructor destroy);


/// @brief Reallocate Vector::data
///
/// Used to @b increase the vector's capacity
///
/// @param v Pointer to a Vector
/// @param new_capacity Desired new capacity
///
/// @warning Can move @b Vector::data and invalidate pointers obtained
/// from @b vector_get, @b vector_get_const or @b Vector::data
void vector_realloc(Vector* v, size_t new_capacity);


/// @brief Add a new element to the end of the vector
///
/// @param v Pointer to a Vector
/// @param element Pointer to the element
///
/// Copies @p elem_size bytes from @p element; does not consume it.
/// If @p element points into @p v->data and this call grows the vector,
/// reallocation can invalidate @p element before it is copied. Copy the
/// source to independent storage first, or ensure capacity in advance and
/// obtain the source pointer after that operation.
///
/// Pointer fields within the copied bytes remain aliases of the same
/// allocations. @b vector_push does not clone or assume ownership of those
/// allocations; the caller is responsible for the ownership policy and for
/// avoiding double frees through the vector destructor.
/// @warning Can reallocate @b Vector::data and invalidate element pointers
void vector_push(Vector* v, void* element);

/// @brief Replace an element
///
/// Destroys the old element, if a destructor is configured, then copies
/// @p elem_size bytes from @p element. The source must not depend on memory
/// that destroying the old element releases.
void vector_replace(Vector* v, void* element, size_t index);

/// @warning Releases @b Vector::data and, if set, calls @b Vector::destroy
/// for each element; all element pointers become invalid
void vector_free(Vector* v);

/// @warning Can reallocate @b Vector::data and shifts elements after
/// @p index; invalidates existing element pointers
/// Copies @p elem_size bytes from @p element; does not consume it.
void vector_insert(Vector* v, size_t index, void* element);

/// @brief Remove an element, optionally transferring its bytes to @p out
///
/// If @p out is non-NULL, the element is copied there and its destructor
/// is not called; the caller takes responsibility for the transferred
/// value. @p out must point to independent storage large enough for one
/// element and must not overlap the vector's storage. If @p out is NULL,
/// the element destructor is called, if present.
///
/// @warning Shifts elements after @p index; invalidates pointers to the
/// removed element and to shifted elements.
void vector_remove(Vector* v, size_t index, void* out);

/// @warning Destroys the element and shifts the following ones;
/// invalidates pointers to the removed element and to shifted elements
void vector_remove_and_destroy(Vector* v, size_t index);

/// @warning Can reallocate @b Vector::data and invalidate element pointers
void vector_reserve(Vector* v, size_t capacity);

/// @warning Destroys elements in the range and shifts the following ones;
/// invalidates pointers to removed/shifted elements
void vector_remove_range(Vector* v, size_t begin, size_t end);

/// @warning Can reallocate @b Vector::data and shifts elements after
/// @p index; invalidates existing element pointers
void vector_insert_range(
	Vector* v, size_t index, const void* data, size_t count);

// void vector_add_printer(Vector* v, Printer printer);
// void vector_print(Vector* v);

/// @brief Make a slice of elements in the half-open range [begin, end)
///
/// If @p v has a clone callback, it is called for each copied element.
/// Otherwise the slice is a bytewise copy. In that case, if elements own
/// resources, the caller must ensure the copied values will not cause
/// duplicate ownership or destruction. The slice has the same destructor
/// as @p v.
///
/// Empty slices are valid, including [size, size).
///
/// @warning The returned vector owns its element slots. It does not
/// automatically make a shallow copy safe for resource-owning element types.
Vector vector_slice(const Vector* v, size_t begin, size_t end);

int vector_swap(Vector* v, size_t i, size_t j);

/// @brief Return a borrowed pointer to an element
///
/// @return Pointer into @b Vector::data
///
/// @pre @p index must be less than @b Vector::size
///
/// @warning The returned pointer is valid only until the next operation that
/// may reallocate, insert, remove or free elements of the vector. The caller
/// is responsible for re-fetching the pointer after such mutations.
void* vector_get(Vector* v, size_t index);

/// @brief Return a borrowed const pointer to an element
///
/// @warning Same invalidation rules as @b vector_get
const void* vector_get_const(const Vector* v, size_t index);
// void* vector_get_unchecked(Vector* v, size_t index);

/// @brief Copy a vector into a new vector
///
/// Elements are copied with the source clone callback when present;
/// otherwise their bytes are copied directly. The destination keeps the
/// source destructor, so a bytewise copy of resource-owning elements may
/// create duplicate ownership. The caller is responsible for configuring
/// a suitable clone callback or otherwise managing that ownership.
void vector_clone(const Vector* src, Vector* dst);
void vector_cloner(const void* src, void* dst);

#endif
